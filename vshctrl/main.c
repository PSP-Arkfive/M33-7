#include <stdio.h>
#include <fwoffsets.h>
#include <stdlib.h>
#include <string.h>

#include <pspsdk.h>
#include <pspkernel.h>
#include <pspsysmem_kernel.h>
#include <psploadexec_kernel.h>
#include <pspintrman_kernel.h>
#include <pspreg.h>
#include <pspctrl.h>
#include <psprtc.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <psppower.h>
#include <pspsyscon.h>
#include <pspusbdevice.h>
#include <psperror.h>
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#include <pspkdebug.h>
#endif

#include <umd9660_driver.h>
#include <isofs_driver.h>
#include <virtualpbpmgr.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <systemctrl_m33.h>
#include <oe_malloc.h>

#include "main.h"

PSP_MODULE_INFO("VshControl", 0x1007, 1, 3);

#define EBOOT_BIN	"disc0:/PSP_GAME/SYSDIR/EBOOT.BIN"
#define BOOT_BIN	"disc0:/PSP_GAME/SYSDIR/BOOT.BIN"
#define PROGRAM	"ms0:/PSP/GAME/BOOT/EBOOT.PBP"

SEConfigM33 config;
int (* vshmenu_ctrl)(SceCtrlData *pad_data, int count);
static SceUID satelite = -1, usbdev = -1;
static SceKernelLMOption lmoption;
u8 videoiso_mounted, set, return_iso;
int firsttick, ticklast;

void ClearCaches()
{
	sceKernelDcacheWritebackAll();
	sceKernelIcacheClearAll();
}

void ReturnToDisc()
{
	sctrlSEUmountUmd();
	sceKernelCallSubIntrHandler(0x04,0x1a,0,0);
	videoiso_mounted = 0;
}

int LoadExecVSHCommonPatched(int apitype, char *file, struct SceKernelLoadExecVSHParam *param, int unk2)
{
	int k1 = pspSdkSetK1(0);

	sctrlSESetUmdFile("");
	sctrlSESetBootConfFileIndex(BOOT_MODE_NORMAL);

	int index = file ? GetIsoIndex(file) : -1;

	if (index >= 0)
	{
		const char *isofile = virtualpbp_getfilename(index);
		const char *bootfile = config.executebootbin ? BOOT_BIN : EBOOT_BIN;
		param->args = strlen(bootfile) + 1;
		param->argp = (void *)bootfile;
		sctrlSESetUmdFile(isofile);

		if (config.umdmode == MODE_MARCH33)
		{
			sctrlSESetBootConfFileIndex(BOOT_MODE_MARCH33);
		}
		else if (config.umdmode == MODE_NP9660)
		{
			sctrlSESetBootConfFileIndex(BOOT_MODE_NP9660);
		}
		else
		{
			sctrlSESetBootConfFileIndex(BOOT_MODE_NORMAL);
		}

		pspSdkSetK1(k1);
		return sctrlKernelLoadExecVSHWithApitype(0x120, bootfile, param);
	}

	else if (file && param && strstr(file, "EBOOT.BIN"))
	{
		if (config.executebootbin)
		{
			file = BOOT_BIN;
			param->argp = file;
			param->args = strlen(file) + 1;
		}
	}

	pspSdkSetK1(k1);

	return sctrlKernelLoadExecVSHWithApitype(apitype, file, param);
}

int sceRtcGetCurrentClockLocalTimePatched(ScePspDateTime *time)
{
	int res = sceRtcGetCurrentClockLocalTime(time);
	int k1 = pspSdkSetK1(0);

	if (time->day == 2 && time->month == 4)
	{
		time->day = 33;
		time->month = 3;
	}

	pspSdkSetK1(k1);
	return res;
}

int sceCtrlReadBufferPositivePatched(SceCtrlData *pad_data, int count)
{
	int res = sceCtrlReadBufferPositive(pad_data, count);
	int k1 = pspSdkSetK1(0);

	if (config.vshcpuspeed != 0)
	{
		if (!set)
		{
			if (config.vshcpuspeed != 222 && scePowerGetCpuClockFrequencyInt() == 222)
			{
				int tickcurr = sceKernelGetSystemTimeLow();
				if(tickcurr - ticklast >= (10 * 1000 * 1000))
				{
					SetSpeed(config.vshcpuspeed, config.vshbusspeed);
					ticklast = tickcurr;
				}
			}
		}
		else
		{
			int tickcurr = sceKernelGetSystemTimeLow();
			if ((tickcurr - firsttick) >= (10*1000*1000))
			{
				set = 1;
				SetSpeed(config.vshcpuspeed, config.vshbusspeed);
				ticklast = tickcurr;
			}
		}
	}

	if (!sceKernelFindModuleByName("VshCtrlSatelite"))
	{
		if (!sceKernelFindModuleByName("htmlviewer_plugin_module") &&
			!sceKernelFindModuleByName("sceVshOSK_Module") &&
			!sceKernelFindModuleByName("camera_plugin_module"))
		{
			if (pad_data->Buttons & PSP_CTRL_SELECT)
			{
				sceKernelSetDdrMemoryProtection((void *)0x08400000, 4*1024*1024, 0xF);

				lmoption.size = sizeof(lmoption);
				lmoption.mpidtext = 5;
				lmoption.mpiddata = 5;
				lmoption.access = 1;
				satelite = sceKernelLoadModule("flash0:/vsh/module/satelite.prx", 0, &lmoption);

				if (satelite >= 0)
				{
					char *argp;
					SceSize args;

					if (videoiso_mounted)
					{
						argp = sctrlSEGetUmdFile();
						args = strlen(argp)+1;
					}
					else
					{
						argp = NULL;
						args = 0;
					}

					sceKernelStartModule(satelite, args, argp, NULL, NULL);

					pad_data->Buttons &= ~(PSP_CTRL_SELECT);
				}
			}
		}
	}
	else
	{
		if (vshmenu_ctrl)
		{
			vshmenu_ctrl(pad_data, count);
		}
		else if (satelite >= 0)
		{
			if (sceKernelStopModule(satelite, 0, NULL, NULL, NULL) >= 0)
			{
				sceKernelUnloadModule(satelite);
			}
		}
	}

	pspSdkSetK1(k1);
	return res;
}

int vctrlVSHRegisterVshMenu(int (* ctrl)(SceCtrlData *, int))
{
	int k1 = pspSdkSetK1(0);

	vshmenu_ctrl = (void *)(0x80000000 | (u32)ctrl);

	pspSdkSetK1(k1);
	return 0;
}

int vctrlVSHExitVSHMenu(SEConfig *conf, char *videoiso, int disctype)
{
	int k1 = pspSdkSetK1(0);
	int oldspeed = config.vshcpuspeed;
	int changed = memcmp(&config, conf, sizeof(SEConfigM33)) != 0;
	int result = 0;

	memcpy(&config, conf, sizeof(SEConfigM33));
	if (changed)
		result = sctrlSESetConfig((SEConfig *)&config);

	if (set)
	{
		if (config.vshcpuspeed != oldspeed)
		{
			if (config.vshcpuspeed)
				SetSpeed(config.vshcpuspeed, config.vshbusspeed);
			else
				SetSpeed(222, 111);
		}
	}

	if (!videoiso)
	{
		if (videoiso_mounted)
			ReturnToDisc();
	}
	else
	{
		sctrlSESetDiscType(disctype);

		if (!videoiso_mounted)
		{
			sctrlSESetDiscOut(1);
			videoiso_mounted = 1;
		}
		else
		{
			if (strcmp(sctrlSEGetUmdFile(), videoiso) == 0)
				goto done;

			sctrlSEUmountUmd();
		}

		sctrlSEMountUmdFromFile(videoiso, 0, 0);
	}

done:
	vshmenu_ctrl = NULL;
	pspSdkSetK1(k1);
	return result;
}

int sceIoDevctlPatched(const char *dev, unsigned int cmd, void *indata, int inlen, void *outdata, int outlen)
{
	int res = sceIoDevctl(dev, cmd, indata, inlen, outdata, outlen);

	if (cmd == 0x01E18030 && videoiso_mounted)
	{
		res = 1;
	}

	return res;
}

int (*getVersion)(void *, int, int *);
int GetVersionHook(void *buffer, int bufferlen, int *len)
{
	int ret = getVersion(buffer, bufferlen, len);

	int k1 = pspSdkSetK1(0);

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (ret >= 0 && buffer && len && *len >= (int)(sizeof("release:" FW_VERSION_STR) - 1) &&
	    *len <= bufferlen && memcmp(buffer, "release:" FW_VERSION_STR, sizeof("release:" FW_VERSION_STR) - 1) == 0)
#else
	if (strstr(buffer, "release:5.02"))
#endif
	{
		int fd = sceIoOpen("flash0:/vsh/etc/version.txt", 1, 0);
		if (fd < 0)
		{
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
			pspSdkSetK1(k1);
#endif
			return fd;
		}

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		int size = sceIoRead(fd, buffer, bufferlen);
		sceIoClose(fd);
		if (size < 0)
		{
			pspSdkSetK1(k1);
			return size;
		}
		*len = size;
#else
		*len = sceIoRead(fd, buffer, bufferlen);
		sceIoClose(fd);
#endif

		ret = 0;
	}

	pspSdkSetK1(k1);
	return ret;
}

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
static void CleanupUsbDevice401(void)
{
	int cleanup = pspUsbDeviceFinishDevice();
	if (cleanup >= 0)
	{
		cleanup = sceKernelStopModule(usbdev, 0, NULL, NULL, NULL);
		if (cleanup >= 0)
		{
			cleanup = sceKernelUnloadModule(usbdev);
			if (cleanup >= 0)
				usbdev = -1;
		}
		if (return_iso)
		{
			sctrlSESetDiscOut(1);
			int restore = sctrlSEMountUmdFromFile(sctrlSEGetUmdFile(), 0, 0);
			if (restore < 0)
				Kprintf("USB video ISO restore failed: 0x%08X\n", (unsigned int)restore);
			else
			{
				videoiso_mounted = 1;
				return_iso = 0;
			}
		}
	}
	if (cleanup < 0)
		Kprintf("USB device cleanup failed: 0x%08X\n", (unsigned int)cleanup);
}
#endif

int sceUsbStartPatched(const char* driverName, int size, void *args)
{
	int k1 = pspSdkSetK1(0);
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	int device_set = 0;
#endif

	if (!strcmp(driverName, PSP_USBSTOR_DRIVERNAME) && config.usbdevice >= 1 && config.usbdevice <= 5)
	{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		int status = 0;
		usbdev = sceKernelLoadModule("flash0:/kd/usbdevice.prx", 0, NULL);
		if (usbdev < 0)
		{
			pspSdkSetK1(k1);
			return usbdev;
		}

		int result = sceKernelStartModule(usbdev, 0, NULL, &status, NULL);
		if (result < 0 || status < 0)
		{
			int cleanup = sceKernelUnloadModule(usbdev);
			if (cleanup < 0)
				Kprintf("USB device module unload failed: 0x%08X\n", (unsigned int)cleanup);
			else
				usbdev = -1;
			pspSdkSetK1(k1);
			return result < 0 ? result : status;
		}
#endif
		if (videoiso_mounted && config.usbdevice == 5)
		{
			return_iso = 1;
			ReturnToDisc();
		}

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		int res = pspUsbDeviceSetDevice(config.usbdevice-1, 0, 0);
		if (res < 0)
		{
			CleanupUsbDevice401();
			pspSdkSetK1(k1);
			return res;
		}
		device_set = 1;
#else
		usbdev = sceKernelLoadModule("flash0:/kd/usbdevice.prx", 0, NULL);
		if (usbdev >= 0)
		{
			if (sceKernelStartModule(usbdev, 0, NULL, NULL, NULL) >= 0)
			{
				int res = pspUsbDeviceSetDevice(config.usbdevice-1, 0, 0);
				if (res < 0)
				{
					pspUsbDeviceFinishDevice();
				}
			}
		}
#endif
	}

	pspSdkSetK1(k1);
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	int res = sceUsbStart(driverName, size, args);
	if (res < 0 && device_set)
	{
		k1 = pspSdkSetK1(0);
		CleanupUsbDevice401();
		pspSdkSetK1(k1);
	}
	return res;
#else
	return sceUsbStart(driverName, size, args);
#endif
}

int sceUsbStopPatched(const char* driverName, int size, void *args)
{
	int res = sceUsbStop(driverName, size, args);
	int k1 = pspSdkSetK1(0);

	if (!strcmp(driverName, PSP_USBSTOR_DRIVERNAME) && usbdev >= 0 && config.usbdevice >= 1 && config.usbdevice <= 5)
	{
		pspUsbDeviceFinishDevice();

		if (sceKernelStopModule(usbdev, 0, NULL, NULL, NULL) >= 0)
		{
			sceKernelUnloadModule(usbdev);
			usbdev = -1;
		}

		if (return_iso && config.usbdevice == 5)
		{
			sctrlSESetDiscOut(1);
			sctrlSEMountUmdFromFile(sctrlSEGetUmdFile(), 0, 0);
			videoiso_mounted = 1;
			return_iso = 0;
		}
	}

	pspSdkSetK1(k1);
	return res;
}

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#define VSH_420(v420, other) (sceKernelGetModel() == 2 ? (v420) : (other))
#else
#define VSH_420(v420, other) (other)
#endif

void PatchVshMain(u32 text_addr)
{
	// Allow old sfo's.
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#if _PSP_FW_VERSION == 401 && defined(FW_TT)
	_sw(NOP, text_addr + 0xEED8);
	_sw(NOP, text_addr + 0xEEE0);
#else
	_sw(NOP, text_addr + VSH_420(0xEAC0, 0xE518));
	_sw(NOP, text_addr + VSH_420(0xEAC8, 0xE520));
#endif
	// The later firmware's additional 512-byte read check is absent here.
#else
	if (sctrlHENIsTestingTool())
	{
		_sw(NOP, text_addr + FWOFS(0xF1EC, FWOFS555(0xFA4C, 0xF9FC), 0x10928));
		_sw(NOP, text_addr + FWOFS(0xF1F4, FWOFS555(0xFA54, 0xFA04), 0x10930));
		_sw(FWOFS(0x10000023, 0x10000023, 0x10000026), text_addr + FWOFS(0xFAB4, FWOFS555(0x10314, 0x102E0), 0x11274));
	}
	else
	{
		_sw(NOP, text_addr + FWOFS(0xEE30, 0xF690, 0x10464));
		_sw(NOP, text_addr + FWOFS(0xEE38, 0xF698, 0x1046C));
		_sw(FWOFS(0x10000023, 0x10000023, 0x10000001), text_addr + FWOFS(0xF0D8, 0xF938, 0x10728));
	}
#endif

	IoPatches();

	SceModule *mod = sceKernelFindModuleByName("sceVshBridge_Driver");

	if (!config.novshmenu)
	{
		MAKE_CALL(mod->text_addr + FWOFS401(0x1D0, FWOFS(0x264, 0x264, 0x25C)), sceCtrlReadBufferPositivePatched);
		PatchSyscall(FindProc("sceController_Service", "sceCtrl", 0x1F803938), sceCtrlReadBufferPositivePatched);
	}

	// For umd video iso
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	MAKE_CALL(mod->text_addr + 0x690, sceIoDevctlPatched);
#else
	if (sctrlHENIsTestingTool())
	{
		MAKE_CALL(mod->text_addr + FWOFS(0x854, 0x854, 0x7F8), sceIoDevctlPatched);
	}
	else
	{
		MAKE_CALL(mod->text_addr + FWOFS(0x724, 0x724, 0x7F8), sceIoDevctlPatched);
	}
#endif

	if (config.versiontxt)
	{
		getVersion = (void*)FindProc("sceMesgLed", "sceResmgr", 0x9DC14891);
		PatchSyscall((u32)getVersion, GetVersionHook);
	}

	PatchSyscall(FindProc("sceUSB_Driver", "sceUsb", 0xAE5DE6AF), sceUsbStartPatched);
	PatchSyscall(FindProc("sceUSB_Driver", "sceUsb", 0xC2464FA0), sceUsbStopPatched);

	u32 baryon = 0;
	sceSysconGetBaryonVersion((int *)&baryon);

	if (sctrlHENIsTestingTool())
	{
		if (!(baryon & 1))
		{
			// Fix UMD boot on TestingTool firmware on retail hardware
			REDIRECT_FUNCTION(FindProc("sceVshBridge_Driver", "sceVshBridge", 0x3881F0E1), FindProc("sceVshBridge_Driver", "sceVshBridge", 0x49B2179B));
			REDIRECT_FUNCTION(FindProc("sceVshBridge_Driver", "sceVshBridge", 0xED3F2993), FindProc("sceVshBridge_Driver", "sceVshBridge", 0x524EE9AE));
		}
	}
	else
	{
		if ((baryon & 1))
		{
			// Fix UMD boot on retail firmware on TestingTool hardware
			REDIRECT_FUNCTION(FindProc("sceVshBridge_Driver", "sceVshBridge", 0x49B2179B), FindProc("sceVshBridge_Driver", "sceVshBridge", 0x3881F0E1));
			REDIRECT_FUNCTION(FindProc("sceVshBridge_Driver", "sceVshBridge", 0x524EE9AE), FindProc("sceVshBridge_Driver", "sceVshBridge", 0xED3F2993));
		}
	}

	ClearCaches();
}

wchar_t verinfo[] = L"" FW_VERSION_STR " M33  ";
wchar_t verinfo_tt[] = L"" FW_VERSION_STR " TestingTool M33  ";
void PatchSysconfPlugin(u32 text_addr)
{
	int version = sctrlSEGetVersion() & 0xF;
#if _PSP_FW_VERSION == 401 && defined(FW_TT)
	int tt = 1;
#else
	int tt = FWOFS401(0, sctrlHENIsTestingTool());
#endif
	wchar_t *info = tt ? verinfo_tt : verinfo;

	if (version)
	{
		((char *)info)[tt ? 40 : 16] = '-';
		((char *)info)[tt ? 42 : 18] = '1' + version;
	}

	// Testing Tool sysconf has the version string and its reference at different offsets (5.02 TT)
#if _PSP_FW_VERSION == 401 && defined(FW_TT)
	u32 version_text = text_addr + 0x241E4;
	u32 lui_ofs = 0x16018;
	u32 ori_ofs = 0x1601C;
#else
	u32 version_text = text_addr + VSH_420(0x20E94, FWOFS401(0x20F18, (tt ? FWOFS555(0x24D0C, 0x24660) : FWOFS(0x23DE0, 0x235D4, 0x29458))));
	u32 lui_ofs = VSH_420(0x13DE4, FWOFS401(0x141F0, (tt ? FWOFS555(0x16EB4, 0x16E9C) : FWOFS(0x15EE0, 0x15D74, 0x18508))));
	u32 ori_ofs = VSH_420(0x13DE8, FWOFS401(0x141F4, (tt ? FWOFS555(0x16EB8, 0x16EA0) : FWOFS(0x15EE4, 0x15D78, 0x1850C))));
#endif

	// lui v0, addrhigh
	_sw(0x3c020000 | (version_text >> 16), text_addr + lui_ofs);
	// ori v0, v0, addrlow
	_sw(0x34420000 | (version_text & 0xFFFF), text_addr + ori_ofs);

	memcpy((void *) version_text, info, tt ? sizeof(verinfo_tt) : sizeof(verinfo));

	ClearCaches();
}

void PatchMsVideoMainPlugin(u32 text_addr)
{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	_sh(0xfe00, text_addr + VSH_420(0x30374, 0x2F90C));
	_sh(0xfe00, text_addr + VSH_420(0x32A3C, 0x31FF0));
	_sh(0xfe00, text_addr + VSH_420(0x32AB0, 0x32064));
	_sh(0xfe00, text_addr + VSH_420(0x38598, 0x37C6C));
	_sh(0xfe00, text_addr + VSH_420(0x5FD74, 0x59B5C));

	_sh(0x4003, text_addr + VSH_420(0x329D8, 0x31F8C));
	_sh(0x4003, text_addr + VSH_420(0x32A64, 0x32018));
	_sh(0x4003, text_addr + VSH_420(0x381E8, 0x378BC));
	// These paths have the 10000 bitrate limit on 5.00.
	_sh(0x2711, text_addr + VSH_420(0x32B58, 0x3210C));
	_sh(0x2711, text_addr + VSH_420(0x38278, 0x3794C));
#else
	// Patch resolution limit to 130560 pixels (480x272)
	_sh(0xfe00, text_addr+FWOFS(0x2F3E4, 0x2F77C, 0x353B8));
	_sh(0xfe00, text_addr+FWOFS(0x2F46C, 0x2F804, 0x35440));
	_sh(0xfe00, text_addr+FWOFS(0x31B88, 0x32118, 0x37E7C));
	_sh(0xfe00, text_addr+FWOFS(0x31BFC, 0x3218C, 0x3E7C0));
	_sh(0xfe00, text_addr+FWOFS(0x31D08, 0x32278, 0x37E7C));
	_sh(0xfe00, text_addr+FWOFS(0x377A4, 0x37EA8, 0x37E7C));
	_sh(0xfe00, text_addr+FWOFS(0x5EB20, 0x5F20C, 0x6D12C));

	// Patch bitrate limit 768+2 (increase to 16384+2)
	_sh(0x4003, text_addr+FWOFS(0x31B24, 0x320B4, 0x37DF4));
	_sh(0x4003, text_addr+FWOFS(0x31BB0, 0x32140, 0x37E3C));

	// Patch bitrate limit 4000 (increase to 16384+2)
	_sh(0x4003, text_addr+FWOFS(0x373BC, 0x37AC0, 0x3D810));
#endif

	ClearCaches();
}

void PatchGamePlugin(u32 text_addr)
{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#if _PSP_FW_VERSION == 401 && defined(FW_TT)
	_sw(0x03e00008, text_addr + 0x13764);
	_sw(0x00001021, text_addr + 0x13768);

	if (config.hidepics)
	{
		_sw(0x00601021, text_addr + 0x11770);
		_sw(0x00601021, text_addr + 0x1177C);
	}
#else
	_sw(0x03e00008, text_addr + VSH_420(0x11524, 0x11588));
	_sw(0x00001021, text_addr + VSH_420(0x11528, 0x1158C));

	if (config.hidepics)
	{
		_sw(0x00601021, text_addr + VSH_420(0xF594, 0xF5F8));
		_sw(0x00601021, text_addr + VSH_420(0xF5A0, 0xF604));
	}
#endif
#else
	if (sctrlHENIsTestingTool())
	{
		// New Patch (3.71+)
		_sw(0x03e00008, text_addr + FWOFS(0x14140, FWOFS555(0x15E60, 0x153A0), 0x2041C));
		_sw(0x00001021, text_addr + FWOFS(0x14144, FWOFS555(0x15E64, 0x153A4), 0x20420));

		if (config.hidepics)
		{
			// Hide pic0.png+pic1.png
			// mov v0, v1
			_sw(0x00601021, text_addr + FWOFS(0x12120, FWOFS555(0x1338C, 0x13380), 0x17440));
			_sw(0x00601021, text_addr + FWOFS(0x1212C, FWOFS555(0x13398, 0x1338C), 0x1744C));
		}
	}
	else
	{
		// New Patch (3.71+)
		_sw(0x03e00008, text_addr+FWOFS(0x11764, 0x129D0, 0x16A4C));
		_sw(0x00001021, text_addr+FWOFS(0x11768, 0x129D4, 0x16A50));

		if (config.hidepics)
		{
			// Hide pic0.png+pic1.png
			// mov v0, v1
			_sw(0x00601021, text_addr+FWOFS(0xF7A8, 0x10A14, 0x1488C));
			_sw(0x00601021, text_addr+FWOFS(0xF7B4, 0x10A20, 0x14898));
		}
	}
#endif

	ClearCaches();
}

#undef VSH_420

STMOD_HANDLER previous;
int OnModuleStart(SceModule *mod)
{
	char *modname = mod->modname;
	u32 text_addr = mod->text_addr;

	if (strcmp(modname, "vsh_module") == 0)
	{
		PatchVshMain(text_addr);
	}

	else if (strcmp(modname, "sysconf_plugin_module") == 0)
	{
		PatchSysconfPlugin(text_addr);
	}

	else if (strcmp(modname, "msvideo_main_plugin_module") == 0)
	{
		PatchMsVideoMainPlugin(text_addr);
	}

	else if (strcmp(modname, "game_plugin_module") == 0)
	{
		PatchGamePlugin(text_addr);
	}

	if (!previous)
		return 0;

	return previous(mod);
}

#define LOADEXEC570(v04g, v05g) (sceKernelGetModel() == 4 ? v05g : v04g)

int module_start(SceSize args, void *argp)
{
	SceModule *mod = sceKernelFindModuleByName("sceLoadExec");

	MAKE_CALL(mod->text_addr + FWOFS401(0x17C8, FWOFS(0x17FC, FWOFS555(0x18B8, 0x1920), LOADEXEC570(0x1AD8, 0x1D0C))), LoadExecVSHCommonPatched);
	MAKE_CALL(mod->text_addr + FWOFS401(0x17F0, FWOFS(0x1824, FWOFS555(0x18E0, 0x1948), LOADEXEC570(0x1B00, 0x1D34))), LoadExecVSHCommonPatched);
	MAKE_CALL(mod->text_addr + FWOFS401(0x1940, FWOFS(0x1974, FWOFS555(0x1A30, 0x1A98), LOADEXEC570(0x1C78, 0x1EAC))), LoadExecVSHCommonPatched);
	MAKE_CALL(mod->text_addr + FWOFS401(0x1968, FWOFS(0x199C, FWOFS555(0x1A58, 0x1AC0), LOADEXEC570(0x1CA0, 0x1ED4))), LoadExecVSHCommonPatched);

#if _PSP_FW_VERSION == 570
	if (sceKernelGetModel() == 4)
		MAKE_CALL(mod->text_addr + 0x1F9C, LoadExecVSHCommonPatched);
#endif

	PatchSyscall(FindProc("sceRTC_Service", "sceRtc", 0xE7C27D1B), sceRtcGetCurrentClockLocalTimePatched);

	sctrlSEGetConfig((SEConfig *)&config);

	if (config.vshcpuspeed != 0)
		firsttick = sceKernelGetSystemTimeLow();

	ClearCaches();

	previous = sctrlHENSetStartModuleHandler(OnModuleStart);

	return 0;
}
