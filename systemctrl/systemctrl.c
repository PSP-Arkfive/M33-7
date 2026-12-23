#include <pspsdk.h>
#include <fwoffsets.h>
#include <pspkernel.h>
#include <pspthreadman_kernel.h>
#include <psploadcore.h>
#include <pspkerror.h>
#include "main.h"
#include "systemctrl.h"
#include "systemctrl_se.h"
#include "sysmodpatches.h"
#include "umd9660_driver.h"
#include "isofs_driver.h"

int sctrlKernelSetUserLevel(int level)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelGetUserLevel();

	SceModule *mod = sceKernelFindModuleByName("sceThreadManager");
	u32 *thstruct;

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (!mod || mod->nsegment < 2 || !mod->segmentaddr[1] || mod->segmentsize[1] < 0x18)
	{
		pspSdkSetK1(k1);
		return SCE_KERNEL_ERROR_ERROR;
	}
	thstruct = (u32 *)_lw(mod->segmentaddr[1] + 0x14);
	if (!thstruct)
	{
		pspSdkSetK1(k1);
		return SCE_KERNEL_ERROR_ERROR;
	}
#else
	thstruct = (u32 *)_lw(mod->text_addr + FWOFS(0x18D40, 0x18D40, 0x19E40));
#endif

	thstruct[0x14/4] = (level ^ 8) << 28;

	pspSdkSetK1(k1);
	return res;
}

int sctrlKernelSetDevkitVersion(int version)
{
	int k1 = pspSdkSetK1(0);
	int prev = sceKernelDevkitVersion();

	int high = version >> 16;
	int low = version & 0xFFFF;

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	u32 devkit = sctrlHENFindFunction("sceSystemMemoryManager", "SysMemUserForUser", 0x3FC9AE6A);
	if (!devkit || (_lw(devkit) & 0xFFFF0000) != 0x3C030000 ||
	    _lw(devkit + 4) != 0x03E00008 ||
	    (_lw(devkit + 8) & 0xFFFF0000) != 0x34620000)
	{
		pspSdkSetK1(k1);
		return SCE_KERNEL_ERROR_ERROR;
	}
	_sh(high, devkit);
	_sh(low, devkit + 8);
#else
	_sh(high, FWOFS(0x880112F4, FWOFS555(0x880111B0, 0x880111EC), 0x880118C0));
	_sh(low, FWOFS(0x880112FC, FWOFS555(0x880111B8, 0x880111F4), 0x880118C8));
#endif

	ClearCaches();

	pspSdkSetK1(k1);
	return prev;
}

int sctrlHENIsSE()
{
	return 1;
}

int sctrlHENIsDevhook()
{
	return 0;
}

int sctrlHENGetVersion()
{
	return 0x00001000;
}

int sctrlHENGetVersionTool()
{
	return 0xDE000008;
}

int sctrlSEGetVersion()
{
	return 0x00020007;
}

int sctrlKernelLoadExecVSHDisc(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHDisc(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHDiscUpdater(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHDiscUpdater(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHMs1(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHMs1(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHMs2(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHMs2(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHMs3(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHMs3(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHMs4(const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelLoadExecVSHMs4(file, param);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelLoadExecVSHWithApitype(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	SceModule *mod = sceKernelFindModuleByName("sceLoadExec");
	u32 offset = FWOFS401(0x1E1C, FWOFS(0x1E58, FWOFS555(0x1F3C, 0x1FA4), (sceKernelGetModel() == 4 ? 0x23F0 : 0x219C)));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		offset = 0x1E24;
#endif
	int (* LoadExecVSH)(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param, int unk2) = (void *)(mod->text_addr + offset);
	int res = LoadExecVSH(apitype, file, param, 0x10000);
	pspSdkSetK1(k1);

	return res;
}

int sctrlKernelExitVSH(struct SceKernelLoadExecVSHParam *param)
{
	int k1 = pspSdkSetK1(0);
	int res = sceKernelExitVSHVSH(param);
	pspSdkSetK1(k1);

	return res;
}

static void PatchIsofsDriver2()
{
	SceModule *mod = sceKernelFindModuleByName("sceIsofs_driver");
	if (mod)
	{
		_sw(0x03e00008, mod->text_addr + 0x4390);
		_sw(0x34020000, mod->text_addr + 0x4394);
		ClearCaches();
	}
}

int sctrlSEMountUmdFromFile(char *file, int noumd, int isofs)
{
	int k1 = pspSdkSetK1(0);

	sctrlSESetUmdFile(file);

	if (!noumd && !isofs)
	{
		DoAnyUmd();
	}
	else
	{
		int res;
		if ((res = sceIoDelDrv("umd")) < 0)
			return res;

		if ((res = sceIoAddDrv(getumd9660_driver())) < 0)
			return res;
	}

	if (noumd)
	{
		DoNoUmdPatches();
	}

	if (isofs)
	{
		sceIoDelDrv("isofs");
		sceIoAddDrv(getisofs_driver());
		PatchIsofsDriver2();

		sceIoAssign("disc0:", "umd0:", "isofs0:", IOASSIGN_RDONLY, NULL, 0);
	}

	pspSdkSetK1(k1);

	return 0;
}

SceIoDeviceTable *sctrlHENFindDriver(const char *drvname)
{
	int k1 = pspSdkSetK1(0);
	SceModule *mod = sceKernelFindModuleByName("sceIOFileManager");
	u32 text_addr = mod->text_addr;
	u32 offset = FWOFS401(0x27EC, FWOFS(0x2838, 0x2838, 0x2ABC));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		offset = 0x2800;
#endif

	u32 *(* GetDevice)(char *) = (void *)(text_addr + offset);
	u32 *u = GetDevice(drvname);
	if (!u)
	{
		pspSdkSetK1(k1);
		return NULL;
	}

	pspSdkSetK1(k1);

	return (SceIoDeviceTable *) u[1];
}

