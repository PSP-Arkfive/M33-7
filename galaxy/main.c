#include <pspsdk.h>
#include <fwoffsets.h>
#include <pspkernel.h>
#include <pspdebug.h>
#include <psputilsforkernel.h>
#include <pspthreadman_kernel.h>
#include <pspumd.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <systemctrl_m33.h>
#include <umd9660_driver.h>
#include <psperror.h>
#include <pspsysmem_kernel.h>

#include <stdio.h>
#include <string.h>

#include "csoread.h"


PSP_MODULE_INFO("M33GalaxyController", 0x1006, 1, 1);
const int module_sdk_version = 0x03060010;

#define JAL_OPCODE	0x0C000000
#define J_OPCODE	0x08000000
#define SC_OPCODE	0x0000000C
#define JR_RA		0x03e00008

#define NOP	0x00000000

#define MAKE_JUMP(a, f) _sw(J_OPCODE | (((u32)(f) & 0x0ffffffc) >> 2), a);
#define MAKE_CALL(a, f) _sw(JAL_OPCODE | (((u32)(f) >> 2)  & 0x03ffffff), a);

#define MAKE_SYSCALL(a, n) _sw(SC_OPCODE | (n << 6), a);
#define JUMP_TARGET(x) (0x80000000 | ((x & 0x03FFFFFF) << 2))

#define REDIRECT_FUNCTION(a, f) _sw(J_OPCODE | (((u32)(f) >> 2)  & 0x03ffffff), a);  _sw(NOP, a+4);
#define MAKE_DUMMY_FUNCTION0(a) _sw(0x03e00008, a); _sw(0x00001021, a+4);
#define MAKE_DUMMY_FUNCTION1(a) _sw(0x03e00008, a); _sw(0x24020001, a+4);

/*void WriteFile(char *file, void *buf, int size)
{
	SceUID fd = sceIoOpen(file, PSP_O_WRONLY | PSP_O_TRUNC | PSP_O_CREAT, 0777);

	sceIoWrite(fd, buf, size);
	sceIoClose(fd);
}*/

SceUID mount_thread = -1;
SceUID umdfd = -1;
int mounted = 0, cso = 0;
char *umdfile;
int discsize = 0x7FFFFFFF;
u32 text_addr;
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
u32 data_addr;
#define NP_DATA_ADDR(offset) (data_addr + (offset) - 0x5A60)
#else
#define NP_DATA_ADDR(offset) (text_addr + (offset))
#endif
int done;

int (* WaitMemStick)(void);
int (* LockFdMutex)(void);
int (* UnlockFdMutex)(void);

static const u8 dummy_umd_id[16] =
{
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff
};

void ClearCaches()
{
	sceKernelDcacheWritebackAll();
	sceKernelIcacheClearAll();
}

int GetDiscSize()
{
	if (cso == 0)
	{
		return sceIoLseek(umdfd, 0, PSP_SEEK_END) / SECTOR_SIZE;
	}

	return CisofileGetDiscSize(umdfd);
}

int OpenIso()
{
	mounted = 0;
	sceIoClose(umdfd);

	//Kprintf(umdfile);

	while (1)
	{
		umdfd = sceIoOpen(umdfile, PSP_O_RDONLY | 0x000f0000, 0);
		if (umdfd > 0)
		{
			if (FWOFS401(0, sctrlHENIsTestingTool()))
				_sw(umdfd, NP_DATA_ADDR(FWOFS(0x5BC4, FWOFS555(0x6B48, 0x6B88), 0x8824)));
			else
				_sw(umdfd, NP_DATA_ADDR(FWOFS(0x5BA4, 0x6B48, 0x8824)));

			cso = 0;
			if (CisoOpen(umdfd) >= 0)
				cso = 1;

			discsize = GetDiscSize();
			mounted = 1;
			//Kprintf("Mounted succesfull, size %d\n", discsize);
			return 0;
		}

		sceKernelDelayThread(10000);
	}

	//Kprintf("Mounted unsuccesfull.\n");
	return -1;
}

int OpenUmdImage()
{
	umdfile = sctrlSEGetUmdFile();

	//Kprintf("Open umd image.\n");

	WaitMemStick();

	OpenIso();

	int intr = sceKernelCpuSuspendIntr();

	if (FWOFS401(0, sctrlHENIsTestingTool()))
	{
		_sw(0xE0000800, NP_DATA_ADDR(FWOFS(0x5BD4, FWOFS555(0x6B58, 0x6B98), 0x8834)));
		_sw(9, NP_DATA_ADDR(FWOFS(0x5BDC, FWOFS555(0x6B60, 0x6BA0), 0x883C)));
		_sw(discsize, NP_DATA_ADDR(FWOFS(0x5BF0, FWOFS555(0x6B74, 0x6BB4), 0x8850)));
		_sw(discsize, NP_DATA_ADDR(FWOFS(0x5BF8, FWOFS555(0x6B7C, 0x6BBC), 0x8858)));
		_sw(0, NP_DATA_ADDR(FWOFS(0x5B80, FWOFS555(0x6AFC, 0x6B3C), 0x87D4)));
	}
	else
	{
		_sw(0xE0000800, NP_DATA_ADDR(FWOFS(0x5BB4, 0x6B58, 0x8834)));
		_sw(9, NP_DATA_ADDR(FWOFS(0x5BBC, 0x6B60, 0x883C)));
		_sw(discsize, NP_DATA_ADDR(FWOFS(0x5BD0, 0x6B74, 0x8850)));
		_sw(discsize, NP_DATA_ADDR(FWOFS(0x5BD8, 0x6B7C, 0x8858)));
		_sw(0, NP_DATA_ADDR(FWOFS(0x5B60, 0x6AFC, 0x87D4)));
	}

	sceKernelCpuResumeIntr(intr);

	if (!done)
	{
		done = 1;
		sceKernelDelayThread(800000);
	}

	ClearCaches();

	sceKernelSetQTGP3(dummy_umd_id);

	return 0;
}

int ReadUmdFileRetry(void *buf, int size, int fpointer)
{
	int i;

	for (i = 0; i < 0x10; i++)
	{
		if (sceIoLseek32(umdfd, fpointer, PSP_SEEK_SET) < 0)
			OpenIso();
		else
			break;
	}

	if (i == 0x10)
		return SCE_ERROR_ERRNO_ENODEV;

	for (i = 0; i < 0x10; i++)
	{
		int read = sceIoRead(umdfd, buf, size);

		if (read < 0)
			OpenIso();
		else
			return read;
	}

	return SCE_ERROR_ERRNO_ENODEV;
}

int g_args[3];

int ReadUmdFile_(int *args)
{
	int offset = args[0];
	void *buf = (void *)args[1];
	int outsize = args[2];
	int res;

	if (!cso)
	{
		res = ReadUmdFileRetry(buf, outsize, offset);
	}
	else
	{
		res = CisoReadFile(buf, outsize, offset);
	}

	return res;
}

int ReadUmdFile(int offset, void *buf, int outsize)
{
	int res;

	LockFdMutex();

	g_args[0] = offset;
	g_args[1] = (int)buf;
	g_args[2] = outsize;

	res = sceKernelExtendKernelStack(0x2000, (void *)ReadUmdFile_, g_args);

	UnlockFdMutex();

	return res;
}

int sceIoClosePatched(SceUID fd)
{
	int res = sceIoClose(fd);

	if (fd == umdfd)
	{
		umdfd = -1;
		if (FWOFS401(0, sctrlHENIsTestingTool()))
			_sw(umdfd, NP_DATA_ADDR(FWOFS(0x5BC4, FWOFS555(0x6B48, 0x6B88), 0x8824)));
		else
			_sw(umdfd, NP_DATA_ADDR(FWOFS(0x5BA4, 0x6B48, 0x8824)));

		ClearCaches();
	}

	return res;
}

SceUID sceKernelCreateThreadPatched(const char *name, SceKernelThreadEntry entry, int initPriority,
                             int stackSize, SceUInt attr, SceKernelThreadOptParam *option)
{
	SceUID res = sceKernelCreateThread(name, entry, initPriority, stackSize, attr, option);

	if (strncmp(name, "SceNpUmdMount", 13) == 0)
	{
		mount_thread = res;
	}

	return res;
}

int sceKernelStartThreadPatched(SceUID thid, SceSize arglen, void *argp)
{
	if (thid == mount_thread)
	{
		SceModule *mod = sceKernelFindModuleByName("sceNp9660_driver");
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		if (!mod || mod->nsegment < 2 || !mod->segmentaddr[1] || mod->segmentsize[1] < 0x17C)
			return SCE_KERNEL_ERROR_ERROR;
		data_addr = mod->segmentaddr[1];
#endif
		text_addr = mod->text_addr;

		if (FWOFS401(0, sctrlHENIsTestingTool()))
		{
			_sw(0x3c028000, text_addr + FWOFS(0x3308, FWOFS555(0x3350, 0x3370), 0x38C8));
			MAKE_CALL(text_addr + FWOFS(0x331C, FWOFS555(0x3364, 0x3384), 0x38DC), OpenUmdImage);
			MAKE_CALL(text_addr + FWOFS(0x3938, FWOFS555(0x3A70, 0x3A90), 0x4058), ReadUmdFile);
			MAKE_CALL(text_addr + FWOFS(0x4DFC, FWOFS555(0x5070, 0x5090), 0x56C0), ReadUmdFile);
			MAKE_JUMP(text_addr + FWOFS(0x51FC, FWOFS555(0x60F8, 0x6124), 0x7B9C), sceIoClosePatched);
			WaitMemStick = (void *)(text_addr + FWOFS(0x2F50, FWOFS555(0x2F98, 0x2FB8), 0x34B4));
			LockFdMutex = (void *)(text_addr + FWOFS(0x44B4, FWOFS555(0x4770, 0x4790), 0x4DC0));
			UnlockFdMutex = (void *)(text_addr + FWOFS(0x450C, FWOFS555(0x47E0, 0x4800), 0x4E30));
		}
		else
		{
			_sw(0x3c028000, text_addr + FWOFS(0x32E8, 0x3350, 0x38C8));
			MAKE_CALL(text_addr + FWOFS(0x32FC, 0x3364, 0x38DC), OpenUmdImage);
			MAKE_CALL(text_addr + FWOFS(0x3918, 0x3A70, 0x4058), ReadUmdFile);
			MAKE_CALL(text_addr + FWOFS(0x4DDC, 0x5070, 0x56C0), ReadUmdFile);
			MAKE_JUMP(text_addr + FWOFS(0x51DC, 0x60F8, 0x7B9C), sceIoClosePatched);
			WaitMemStick = (void *)(text_addr + FWOFS(0x2F30, 0x2F98, 0x34B4));
			LockFdMutex = (void *)(text_addr + FWOFS(0x4494, 0x4770, 0x4DC0));
			UnlockFdMutex = (void *)(text_addr + FWOFS(0x44EC, 0x47E0, 0x4E30));
		}

		ClearCaches();
	}

	return sceKernelStartThread(thid, arglen, argp);
}

int module_start(SceSize args, void *argp)
{
	SceModule *mod;

	mod = sceKernelFindModuleByName("sceThreadManager");
	_sw((u32)sceKernelCreateThreadPatched, mod->text_addr + FWOFS401(0x17D8C, FWOFS(0x17DEC, 0x17DEC, 0x19198)));
	_sw((u32)sceKernelStartThreadPatched, mod->text_addr + FWOFS401(0x17F24, FWOFS(0x17F88, 0x17F88, 0x19338)));

	ClearCaches();

	while (1)
	{
		SceUID fd = sceIoOpen(sctrlSEGetUmdFile(), PSP_O_RDONLY, 0);
		if (fd >= 0)
		{
			sceIoClose(fd);
			break;
		}

		sceKernelDelayThread(10000);
	}

	return 0;
}



