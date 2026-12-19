#include <fwoffsets.h>
#include <pspsdk.h>
#include <pspkernel.h>
#include <pspsysmem_kernel.h>
#include <psploadexec_kernel.h>
#include <pspreg.h>
#include <pspctrl.h>
#include <psprtc.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <psppower.h>
#include <umd9660_driver.h>
#include <isofs_driver.h>
#include <virtualpbpmgr.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <oe_malloc.h>
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

SceUID gamedfd = -1, isodfd = -1, overiso = 0, paramsfo = -1;
int vpbpinited = 0, isoindex = 0, cachechanged = 0;
VirtualPbp vpbp;
VirtualPbp *cache = NULL;
u8 referenced[32];
char* isopath = "ms0:/ISO";

int GetIsoIndex(const char *file)
{
	char number[5];

	if (strstr(file, "/PSP/GAME/MMMMMISO") != file+4)
		return -1;

	char *p = strchr(file+17, '/');

	if (!p)
		return strtol(file+22, NULL, 10);

	memset(number, 0, 5);
	strncpy(number, file+22, p-(file+22));

	return strtol(number, NULL, 10);
}

int CorruptIconPatch(char *name)
{
	char path[256];
	sprintf(path, "ms0:/PSP/GAME/%s%%/EBOOT.PBP", name);
	path[0] = isopath[0];
	path[1] = isopath[1];

	SceIoStat stat;
	memset(&stat, 0, sizeof(stat));

	if (sceIoGetstat(path, &stat) >= 0)
	{
		strcpy(name, "__SCE"); // hide icon

		return 1;
	}

	return 0;
}

void ApplyIsoNamePatch(SceIoDirent *dir)
{
	if (dir->d_name[0] != '.')
	{
		memset(dir->d_name, 0, 256);
		sprintf(dir->d_name, "MMMMMISO%d", isoindex++);
	}
}

int ReadCache()
{
	SceUID fd;
	int i;

	if (!cache)
	{
		cache = (VirtualPbp *)oe_malloc(32*sizeof(VirtualPbp));
	}

	memset(cache, 0, sizeof(VirtualPbp)*32);
	memset(referenced, 0, sizeof(referenced));

	for (i = 0; i < 0x10; i++)
	{
		char* isocache = "ms0:/PSP/SYSTEM/isocache.bin";
		isocache[0] = isopath[0];
		isocache[1] = isopath[1];
		fd = sceIoOpen(isocache, PSP_O_RDONLY, 0);

		if (fd >= 0)
			break;
	}

	if (i == 0x10)
		return -1;

	sceIoRead(fd, cache, sizeof(VirtualPbp)*32);
	sceIoClose(fd);

	return 0;
}

int SaveCache()
{
	SceUID fd;
	int i;

	if (!cache)
		return -1;

	for (i = 0; i < 32; i++)
	{
		if (cache[i].isofile[0] != 0 && !referenced[i])
		{
			cachechanged = 1;
			memset(&cache[i], 0, sizeof(VirtualPbp));
		}
	}

	if (!cachechanged)
		return 0;

	cachechanged = 0;

	for (i = 0; i < 0x10; i++)
	{
		char* isocache = "ms0:/PSP/SYSTEM/isocache.bin";
		isocache[0] = isopath[0];
		isocache[1] = isopath[1];
		fd = sceIoOpen(isocache, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);

		if (fd >= 0)
			break;
	}

	if (i == 0x10)
		return -1;

	sceIoWrite(fd, cache, sizeof(VirtualPbp)*32);
	sceIoClose(fd);

	return 0;
}

int IsCached(char *isofile, ScePspDateTime *mtime, VirtualPbp *res)
{
	int i;

	for (i = 0; i < 32; i++)
	{
		if (cache[i].isofile[0] != 0)
		{
			if (strcmp(cache[i].isofile, isofile) == 0)
			{
				if (memcmp(mtime, &cache[i].mtime, sizeof(ScePspDateTime)) == 0)
				{
					memcpy(res, &cache[i], sizeof(VirtualPbp));
					referenced[i] = 1;
					return 1;
				}
			}
		}
	}

	return 0;
}

int Cache(VirtualPbp *pbp)
{
	int i;

	for (i = 0; i < 32; i++)
	{
		if (cache[i].isofile[0] == 0)
		{
			referenced[i] = 1;
			memcpy(&cache[i], pbp, sizeof(VirtualPbp));
			cachechanged = 1;
			return 1;
		}
	}

	return 0;
}

SceUID sceIoDopenPatched(const char *dirname)
{
	int res, game = 0, index;
	int k1 = pspSdkSetK1(0);

	index = GetIsoIndex(dirname);
	if (index >= 0)
	{
		int res = virtualpbp_open(index);

		pspSdkSetK1(k1);
		return res;
	}

	if (strcmp(dirname+4, "/PSP/GAME") == 0)
	{
		game = 1;
		isopath[0] = dirname[0];
		isopath[1] = dirname[1];
	}

	pspSdkSetK1(k1);
	res = sceIoDopen(dirname);
	pspSdkSetK1(0);

	if (game)
	{
		gamedfd = res;
		overiso = 0;
	}

	pspSdkSetK1(k1);
	return res;
}

int sceIoDreadPatched(SceUID fd, SceIoDirent *dir)
{
	int res;
	u32 k1 = pspSdkSetK1(0);

	if (vpbpinited)
	{
		res = virtualpbp_dread(fd, dir);
		if (res >= 0)
		{
			pspSdkSetK1(k1);
			return res;
		}
	}

	if (fd >= 0)
	{
		if (fd == gamedfd)
		{
			if (isodfd < 0 && !overiso)
			{
				isodfd = sceIoDopen(isopath);

				if (isodfd >= 0)
				{
					SceUID probe_fd = sceIoDopen(isopath);
					if (probe_fd >= 0)
					{
						SceIoDirent probe;
						int probe_result;
						do
						{
							memset(&probe, 0, sizeof(probe));
							probe_result = sceIoDread(probe_fd, &probe);
						} while (probe_result > 0 &&
						         (!strcmp(probe.d_name, ".") ||
						          !strcmp(probe.d_name, "..")));
						sceIoDclose(probe_fd);

						if (probe_result == 0)
						{
							sceIoDclose(isodfd);
							isodfd = -1;
							overiso = 1;
						}
					}

					if (isodfd >= 0)
					{
						if (!vpbpinited)
						{
							virtualpbp_init();
							vpbpinited = 1;
						}
						else
						{
							virtualpbp_reset();
						}

						ReadCache();
						isoindex = 0;
					}
				}
				else
				{
					overiso = 1;
				}
			}

			if (isodfd >= 0)
			{
NEXT:
				if ((res = sceIoDread(isodfd, dir)) > 0)
				{
					char fullpath[128];
					int  res2 = -1;
					int  docache;

					if (!FIO_S_ISDIR(dir->d_stat.st_mode))
					{
						strcpy(fullpath, isopath);
						strcat(fullpath, "/");
						strcat(fullpath, dir->d_name);

						if (IsCached(fullpath, &dir->d_stat.sce_st_mtime, &vpbp))
						{
							res2 = virtualpbp_fastadd(&vpbp);
							docache = 0;
						}
						else
						{
							res2 = virtualpbp_add(fullpath, &dir->d_stat.sce_st_mtime, &vpbp);
							docache = 1;
						}

						if (res2 >= 0)
						{
							ApplyIsoNamePatch(dir);

							// Fake the entry from file to directory
							dir->d_stat.st_mode = 010777;
							dir->d_stat.st_attr = 0x0010;
							dir->d_stat.st_size = 0;

							// Change the modifcation time to creation time
							memcpy(&dir->d_stat.sce_st_mtime, &dir->d_stat.sce_st_ctime, sizeof(ScePspDateTime));

							if (docache)
							{
								Cache(&vpbp);
							}

							if (videoiso_mounted)
								ReturnToDisc();
						}
					}
					else
					{
						goto NEXT;
					}

					pspSdkSetK1(k1);
					return res;
				}

				else
				{
					sceIoDclose(isodfd);
					isodfd = -1;
					overiso = 1;
				}
			}
		}
	}

	res = sceIoDread(fd, dir);

	if (res > 0)
	{
		if (config.hidecorrupt)
			CorruptIconPatch(dir->d_name);
	}

	pspSdkSetK1(k1);
	return res;
}

int sceIoDclosePatched(SceUID fd)
{
	u32 k1 = pspSdkSetK1(0);
	int res;

	if (vpbpinited)
	{
		res = virtualpbp_close(fd);
		if (res >= 0)
		{
			pspSdkSetK1(k1);
			return res;
		}
	}

	if (fd == gamedfd)
	{
		gamedfd = -1;
		overiso = 0;
		SaveCache();
	}

	pspSdkSetK1(k1);
	return sceIoDclose(fd);
}

SceUID sceIoOpenPatched(const char *file, int flags, SceMode mode)
{
	u32 k1 = pspSdkSetK1(0);

	int index = GetIsoIndex(file);
	if (index >= 0)
	{
		if (videoiso_mounted)
			ReturnToDisc();

		int res = virtualpbp_open(index);

		pspSdkSetK1(k1);
		return res;
	}

	if (strstr(file, "disc0:/PSP_GAME/PARAM.SFO"))
	{
		pspSdkSetK1(k1);
		paramsfo = sceIoOpen(file, flags, mode);
		return paramsfo;
	}

	pspSdkSetK1(k1);

	return sceIoOpen(file, flags, mode);
}

int sceIoClosePatched(SceUID fd)
{
	u32 k1 = pspSdkSetK1(0);
	int res = -1;

	if (vpbpinited)
	{
		res = virtualpbp_close(fd);
	}

	if (fd == paramsfo)
	{
		paramsfo = -1;
	}

	pspSdkSetK1(k1);

	if (res < 0)
		return sceIoClose(fd);

	return res;
}

int sceIoReadPatched(SceUID fd, void *data, SceSize size)
{
	u32 k1 = pspSdkSetK1(0);
	int res = -1;

	if (vpbpinited)
	{
		res = virtualpbp_read(fd, data, size);
	}

	if (fd == paramsfo)
	{
		int i;

		pspSdkSetK1(k1);
		res = sceIoRead(fd, data, size);
		pspSdkSetK1(0);

		if (res > 4)
		{
			for (i = 0; i < res-4; i++)
			{
				if (memcmp(data+i, "5.", 2) == 0)
				{
					if (strlen(data+i) == 4)
					{
						memcpy(data+i, "5.02", 4);
						break;
					}
				}
			}
		}

		pspSdkSetK1(k1);
		return res;
	}

	pspSdkSetK1(k1);

	if (res < 0)
		return sceIoRead(fd, data, size);

	return res;
}

SceOff sceIoLseekPatched(SceUID fd, SceOff offset, int whence)
{
	u32 k1 = pspSdkSetK1(0);
	int res = -1;

	if (vpbpinited)
	{
		res = virtualpbp_lseek(fd, offset, whence);
	}

	pspSdkSetK1(k1);

	if (res < 0)
		return sceIoLseek(fd, offset, whence);

	return res;
}

int sceIoLseek32Patched(SceUID fd, int offset, int whence)
{
	u32 k1 = pspSdkSetK1(0);
	int res = -1;

	if (vpbpinited)
	{
		res = virtualpbp_lseek(fd, offset, whence);
	}

	pspSdkSetK1(k1);

	if (res < 0)
		return sceIoLseek32(fd, offset, whence);

	return res;
}

int sceIoGetstatPatched(const char *file, SceIoStat *stat)
{
	u32 k1 = pspSdkSetK1(0);

	int index = GetIsoIndex(file);
	if (index >= 0)
	{
		int res = virtualpbp_getstat(index, stat);

		pspSdkSetK1(k1);
		return res;
	}

	pspSdkSetK1(k1);

	return sceIoGetstat(file, stat);
}

int sceIoChstatPatched(const char *file, SceIoStat *stat, int bits)
{
	u32 k1 = pspSdkSetK1(0);

	int index = GetIsoIndex(file);
	if (index >= 0)
	{
		int res = virtualpbp_chstat(index, stat, bits);

		pspSdkSetK1(k1);
		return res;
	}

	pspSdkSetK1(k1);

	return sceIoChstat(file, stat, bits);
}

int sceIoRemovePatched(const char *file)
{
	u32 k1 = pspSdkSetK1(0);

	int index = GetIsoIndex(file);
	if (index >= 0)
	{
		int res = virtualpbp_remove(index);

		pspSdkSetK1(k1);
		return res;
	}

	pspSdkSetK1(k1);

	return sceIoRemove(file);
}

int sceIoRmdirPatched(const char *path)
{
	u32 k1 = pspSdkSetK1(0);

	int index = GetIsoIndex(path);
	if (index >= 0)
	{
		int res = virtualpbp_rmdir(index);

		pspSdkSetK1(k1);
		return res;
	}

	pspSdkSetK1(k1);

	return sceIoRmdir(path);
}

int sceIoMkdirPatched(const char *dir, SceMode mode)
{
	int k1 = pspSdkSetK1(0);

	if (strcmp(dir, "ms0:/PSP/GAME") == 0)
	{
		sceIoMkdir("ms0:/ISO", mode);
		sceIoMkdir("ms0:/ISO/VIDEO", mode);
		sceIoMkdir("ms0:/seplugins", mode);
	}

	pspSdkSetK1(k1);
	return sceIoMkdir(dir, mode);
}

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#define VSH_IO_420(v420, other) (is_420_03g ? (v420) : (other))
#else
#define VSH_IO_420(v420, other) (other)
#endif

void IoPatches()
{
	SceModule *mod;
	u32 text_addr;
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	int is_420_03g = sceKernelGetModel() == 2;
#endif

	mod = sceKernelFindModuleByName("sceIOFileManager");
	text_addr = mod->text_addr;

	// Patcth IoFileMgrForUser syscalls
	PatchSyscall(text_addr + VSH_IO_420(0x1414, FWOFS401(0x1414, FWOFS(0x144C, 0x144C, 0x1440))), sceIoDopenPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x1594, FWOFS401(0x1590, FWOFS(0x15CC, 0x15CC, 0x15B4))), sceIoDreadPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x1644, FWOFS401(0x1640, FWOFS(0x167C, 0x167C, 0x1664))), sceIoDclosePatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3C9C, FWOFS401(0x3C4C, FWOFS(0x3CD0, 0x3CD0, 0x4098))), sceIoOpenPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3C5C, FWOFS401(0x3C0C, FWOFS(0x3C90, 0x3C90, 0x4058))), sceIoClosePatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3DB4, FWOFS401(0x3D64, FWOFS(0x3DE8, 0x3DE8, 0x41A8))), sceIoReadPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3E24, FWOFS401(0x3DD4, FWOFS(0x3E58, 0x3E58, 0x4218))), sceIoLseekPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3E5C, FWOFS401(0x3E0C, FWOFS(0x3E90, 0x3E90, 0x4250))), sceIoLseek32Patched);
	PatchSyscall(text_addr + VSH_IO_420(0x3F50, FWOFS401(0x3F00, FWOFS(0x3F84, 0x3F84, 0x4344))), sceIoGetstatPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3F70, FWOFS401(0x3F20, FWOFS(0x3FA4, 0x3FA4, 0x4364))), sceIoChstatPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x16E4, FWOFS401(0x16E0, FWOFS(0x171C, 0x171C, 0x1708))), sceIoRemovePatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3F10, FWOFS401(0x3EC0, FWOFS(0x3F44, 0x3F44, 0x4304))), sceIoRmdirPatched);
	PatchSyscall(text_addr + VSH_IO_420(0x3EF4, FWOFS401(0x3EA4, FWOFS(0x3F28, 0x3F28, 0x42E8))), sceIoMkdirPatched);
}
#undef VSH_IO_420
