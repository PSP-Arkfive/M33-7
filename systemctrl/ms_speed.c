#include <pspkernel.h>
#include <pspiofilemgr_kernel.h>
#include <pspsysevent.h>
#include <pspkerror.h>
#include <psperror.h>
#include <systemctrl.h>
#include <string.h>

#include "main.h"
#include "ms_speed.h"

#define CACHE_SIZE 4096
#define CACHE_MAX_READ 2048
#define SECTOR_SIZE 512

typedef struct {
	PspIoDrv *driver;
	PspIoDrvFuncs original;
	SceUID lock;
	SceOff offset;
	PspIoDrv *cached_driver;
	unsigned int unit;
	volatile int size;
	volatile unsigned int generation;
	unsigned char data[CACHE_SIZE] __attribute__((aligned(64)));
} MsCache;

static MsCache caches[2];

static MsCache *cacheFor(PspIoDrvFileArg *arg)
{
	if (arg && arg->drv && arg->drv->drv)
	{
		for (int i = 0; i < 2; i++)
			if (caches[i].driver && caches[i].driver->funcs == arg->drv->drv->funcs)
				return &caches[i];
	}
	return NULL;
}

static void invalidate(MsCache *cache)
{
	cache->size = 0;
}

static void unlock(MsCache *cache)
{
	int result = sceKernelSignalSema(cache->lock, 1);
	if (result < 0)
		Kprintf("M33: Memory Stick cache unlock failed: 0x%08X\n", result);
}

static int cacheRead(PspIoDrvFileArg *arg, char *data, int len)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;

	SceOff pos = cache->original.IoLseek(arg, 0, PSP_SEEK_CUR);
	if (pos < 0 || len <= 0 || len > CACHE_MAX_READ ||
	    pos > 0x7fffffffffffffffLL - len ||
	    pos % SECTOR_SIZE || len % SECTOR_SIZE)
	{
		result = cache->original.IoRead(arg, data, len);
		unlock(cache);
		return result;
	}

	if (cache->size > 0 && cache->cached_driver == arg->drv->drv &&
	    cache->unit == arg->fs_num && pos >= cache->offset &&
	    pos - cache->offset <= cache->size &&
	    len <= cache->size - (pos - cache->offset))
	{
		unsigned int generation = cache->generation;
		SceOff next = cache->original.IoLseek(arg, pos + len, PSP_SEEK_SET);
		if (next != pos + len)
		{
			invalidate(cache);
			result = next < 0 ? (int)next : SCE_KERNEL_ERROR_ERROR;
		}
		else
		{
			unsigned int intr = sceKernelCpuSuspendIntr();
			if (generation == cache->generation && cache->size > 0)
			{
				memcpy(data, cache->data + (int)(pos - cache->offset), len);
				result = len;
				sceKernelCpuResumeIntr(intr);
			}
			else
			{
				sceKernelCpuResumeIntr(intr);
				SceOff restored = cache->original.IoLseek(arg, pos, PSP_SEEK_SET);
				result = restored == pos ? cache->original.IoRead(arg, data, len) :
				         restored < 0 ? (int)restored : SCE_KERNEL_ERROR_ERROR;
			}
		}
		unlock(cache);
		return result;
	}

	invalidate(cache);
	unsigned int generation = cache->generation;
	result = cache->original.IoRead(arg, (char *)cache->data, CACHE_SIZE);
	if (result >= len && result <= CACHE_SIZE)
	{
		SceOff next = cache->original.IoLseek(arg, pos + len, PSP_SEEK_SET);
		if (next == pos + len)
		{
			memcpy(data, cache->data, len);
			cache->offset = pos;
			cache->cached_driver = arg->drv->drv;
			cache->unit = arg->fs_num;
			unsigned int intr = sceKernelCpuSuspendIntr();
			cache->size = cache->generation == generation ? result : 0;
			sceKernelCpuResumeIntr(intr);
			result = len;
		}
		else
			result = next < 0 ? (int)next : SCE_KERNEL_ERROR_ERROR;
	}
	else
	{
		SceOff restored = cache->original.IoLseek(arg, pos, PSP_SEEK_SET);
		if (restored == pos)
			result = cache->original.IoRead(arg, data, len);
		else
			result = restored < 0 ? (int)restored : SCE_KERNEL_ERROR_ERROR;
	}
	unlock(cache);
	return result;
}

static int cacheWrite(PspIoDrvFileArg *arg, const char *data, int len)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;
	invalidate(cache);
	result = cache->original.IoWrite(arg, data, len);
	unlock(cache);
	return result;
}

static SceOff cacheSeek(PspIoDrvFileArg *arg, SceOff offset, int whence)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int locked = sceKernelWaitSema(cache->lock, 1, NULL);
	if (locked < 0)
		return locked;
	SceOff result = cache->original.IoLseek(arg, offset, whence);
	unlock(cache);
	return result;
}

static int cacheOpen(PspIoDrvFileArg *arg, char *file, int flags, SceMode mode)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;
	invalidate(cache);
	result = cache->original.IoOpen(arg, file, flags, mode);
	unlock(cache);
	return result;
}

static int cacheClose(PspIoDrvFileArg *arg)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;
	invalidate(cache);
	result = cache->original.IoClose(arg);
	unlock(cache);
	return result;
}

static int cacheIoctl(PspIoDrvFileArg *arg, unsigned int cmd, void *in, int inlen, void *out, int outlen)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;
	invalidate(cache);
	result = cache->original.IoIoctl(arg, cmd, in, inlen, out, outlen);
	unlock(cache);
	return result;
}

static int cacheDevctl(PspIoDrvFileArg *arg, const char *name, unsigned int cmd, void *in, int inlen, void *out, int outlen)
{
	MsCache *cache = cacheFor(arg);
	if (!cache)
		return SCE_KERNEL_ERROR_ERROR;
	int result = sceKernelWaitSema(cache->lock, 1, NULL);
	if (result < 0)
		return result;
	invalidate(cache);
	result = cache->original.IoDevctl(arg, name, cmd, in, inlen, out, outlen);
	unlock(cache);
	return result;
}

static int cacheEvent(int event, char *name, void *param, int *result)
{
	(void)event;
	(void)name;
	(void)param;
	(void)result;
	for (int i = 0; i < 2; i++)
	{
		caches[i].generation++;
		invalidate(&caches[i]);
	}
	return 0;
}

static PspSysEventHandler cache_event = {
	.size = sizeof(PspSysEventHandler),
	.name = "M33MsSpeed",
	.type_mask = 0x00FFFF00,
	.handler = cacheEvent,
};

static int fatms371Installed(void)
{
	static const char *paths[] = {
		"flash0:/kd/_fatmshlp.prx", "flash0:/kd/_fatms371.prx"
	};
	for (int i = 0; i < 2; i++)
	{
		SceUID fd = sceIoOpen(paths[i], PSP_O_RDONLY, 0);
		if (fd == (int)SCE_ERROR_ERRNO_ENOENT)
			return 0;
		if (fd < 0)
			return fd;
		int result = sceIoClose(fd);
		if (result < 0)
			return result;
	}
	return 1;
}

int msSpeedInit(void)
{
	static const char *names[] = { "msstor0p", "eflash0a0f0p" };
	int installed = 0;
	int result = fatms371Installed();
	if (result < 0)
		return result;
	if (result)
	{
		Kprintf("M33: Memory Stick cache disabled because fatms371mod is installed\n");
		return 0;
	}
	result = sceKernelRegisterSysEventHandler(&cache_event);
	if (result < 0)
		return result;

	for (int i = 0; i < 2; i++)
	{
		PspIoDrv *driver = sctrlHENFindDriver(names[i]);
		if (!driver || !driver->funcs)
			continue;
		PspIoDrvFuncs *funcs = driver->funcs;
		if (!funcs->IoRead || !funcs->IoWrite || !funcs->IoLseek ||
		    (i && caches[0].driver && caches[0].driver->funcs == funcs))
			continue;
		result = sceKernelCreateSema("M33MsSpeed", 0, 1, 1, NULL);
		if (result < 0)
		{
			Kprintf("M33: Memory Stick cache semaphore failed: 0x%08X\n", result);
			continue;
		}
		MsCache *cache = &caches[i];
		cache->lock = result;
		cache->original = *funcs;
		cache->driver = driver;
		funcs->IoRead = cacheRead;
		funcs->IoWrite = cacheWrite;
		funcs->IoLseek = cacheSeek;
		if (funcs->IoOpen) funcs->IoOpen = cacheOpen;
		if (funcs->IoClose) funcs->IoClose = cacheClose;
		if (funcs->IoIoctl) funcs->IoIoctl = cacheIoctl;
		if (funcs->IoDevctl) funcs->IoDevctl = cacheDevctl;
		installed++;
	}
	if (!installed)
	{
		sceKernelUnregisterSysEventHandler(&cache_event);
		return SCE_KERNEL_ERROR_ERROR;
	}
	ClearCaches();
	return 0;
}
