#include <pspsdk.h>
#include <fwoffsets.h>
#include <pspkernel.h>
#include <pspinit.h>
#include <pspcrypt.h>
#include <psploadexec_kernel.h>
#include <psputilsforkernel.h>
#include <psppower.h>
#include <pspreg.h>
#include <pspmediaman.h>
#include <pspsysevent.h>
#include <psploadcore.h>
#include <pspsysmem_kernel.h>
#include <pspkerror.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oe_malloc.h>

#include <umd9660_driver.h>
#include <isofs_driver.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <rebootexconfig.h>
#include <ms_speed.h>

#include "sysmodpatches.h"
#include "main.h"
#include "rebootex.h"


SEConfigM33 config;
int bootfile;
int dummy[0x1C/4];
int testingtool = FW_TESTINGTOOL;
int ram2, ram8;

void SetConfig(SEConfig *newconfig)
{
	if (IS_M33_SECONFIG(newconfig)) {
		memcpy(&config, newconfig, sizeof(SEConfigM33));
	}
}

void sctrlSESetBootConfFileIndex(int n)
{
	bootfile = n;
}

u32 FindPowerFunction(u32 nid)
{
	return FindProc("scePower_Service", "scePower", nid);
}

static u32 FindPowerDriverFunction(u32 nid)
{
	return FindProc("scePower_Service", "scePower_driver", nid);
}

int (* scePowerSetCpuClockFrequency_k)(int cpufreq);
int (* scePowerSetBusClockFrequency_k)(int busfreq);
int (* scePowerSetClockFrequency_k)(int cpufreq, int ramfreq, int busfreq);

typedef struct PartitionData
{
	u32 unk[5];
	u32 size;
} PartitionData;

typedef struct SysMemPartition
{
	struct SysMemPartition *next;
	u32	address;
	u32 size;
	u32 attributes;
	PartitionData *data;
} SysMemPartition;

int ApplyMemory()
{
	if (ram2 != 0 && (ram2+ram8) <= 52)
	{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		SceModule *sysmem = sceKernelFindModuleByName("sceSystemMemoryManager");
		u32 partition_offset = 0x3620;
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		if (sceKernelGetModel() == 2)
			partition_offset = 0x3660;
#endif
		if (!sysmem || !sysmem->text_addr || sysmem->text_size < partition_offset + 0x14 ||
		    _lw(sysmem->text_addr + partition_offset) != 0x27BDFFE0 ||
		    _lw(sysmem->text_addr + partition_offset + 4) != 0x2C85000C ||
		    _lw(sysmem->text_addr + partition_offset + 8) != 0xAFBF0014 ||
		    _lw(sysmem->text_addr + partition_offset + 12) != 0x10A00030 ||
		    _lw(sysmem->text_addr + partition_offset + 16) != 0xAFB00010)
			return SCE_KERNEL_ERROR_ERROR;

		SysMemPartition *(* GetPartition)(int partition) = (void *)(sysmem->text_addr + partition_offset);
#else
		SysMemPartition *(* GetPartition)(int partition) = (void *) 0x88003660;
#endif
		SysMemPartition *partition;
		u32 user_size;

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		SysMemPartition *user_partition = GetPartition(PSP_MEMORY_PARTITION_USER);
		SysMemPartition *partition8 = GetPartition(8);
		if (!user_partition || !partition8 || !user_partition->data || !partition8->data)
			return SCE_KERNEL_ERROR_ERROR;
#endif

#if _PSP_FW_VERSION == 570
		if (sceKernelGetModel() == 4)
		{
			if (ram8 == 0)
			{
				SceModule *mod = sceKernelFindModuleByName("sceLoadExec");
				if (!mod || !mod->text_addr || mod->text_size < 0x2244)
					return SCE_KERNEL_ERROR_ERROR;

				u32 addr = mod->text_addr + 0x2240;
				u32 opcode = _lw(addr);
				if (opcode != 0x0205200B && opcode != 0)
					return SCE_KERNEL_ERROR_ERROR;

				// An empty partition 8 cannot hold LoadExec's reboot thread stack.
				_sw(0, addr);
				ClearCaches();
			}

			GetPartition = (void *) 0x88003E30;
		}
#endif
		user_size = (ram2*1024*1024);
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		partition = user_partition;
#else
		partition = GetPartition(PSP_MEMORY_PARTITION_USER);
#endif
		partition->size = user_size;
		partition->data->size = (((user_size >> 8) << 9) | 0xFC);

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
		partition = partition8;
#else
		partition = GetPartition(8);
#endif
		partition->size = (ram8*1024*1024);
		partition->address = 0x88800000 + user_size;
		partition->data->size = (((partition->size >> 8) << 9) | 0xFC);
#if _PSP_FW_VERSION == 570
		if (sceKernelGetModel() == 4)
		{
			volatile u32 *prot = (volatile u32 *) 0xbc000040;
			for (int i = 0; i < 0x10; i++)
				prot[i] = 0xFFFFFFFF;
		}
#endif
	}
	return 0;
}

void PatchUmdCache(u32 text_addr)
{
	if (sceKernelInitKeyConfig() == PSP_INIT_KEYCONFIG_GAME)
	{
		if (sceKernelBootFrom() == PSP_BOOT_MS)
		{
			u32 start_offset = FWOFS401(0xAC0, FWOFS(0xB94, FWOFS555(0xD00, 0xDC0), 0xDC0));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
			if (sceKernelGetModel() == 2)
				start_offset = 0xB58;
#endif
			// Make umdcache exit inmediately so it doesn't alloc memory
			_sw(0x03E00008, text_addr + start_offset);
			_sw(0x24020001, text_addr + start_offset + 4);

			ClearCaches();

			// Unprotect memory
			volatile u32 *prot = (volatile u32 *) 0xbc000040;
			int i;

			for (i = 0; i < 0x10; i++)
				prot[i] = 0xFFFFFFFF;
		}
	}
}

int sctrlHENSetMemory(u32 p2, u32 p8)
{
	if (p2 == 0)
		return 0x80000107;

	if ((p2+p8) > 52)
	{
		return 0x80000107;
	}

	int k1 = pspSdkSetK1(0);

	ram2 = p2;
	ram8 = p8;

	pspSdkSetK1(k1);
	return 0;

}

//////////////////////////////////////////////////////////////

void PatchUmdMan(u32 text_addr)
{
	if (sceKernelBootFrom() == PSP_BOOT_MS)
	{
		// Replace call to sceKernelBootFrom with return PSP_BOOT_DISC
		_sw(0x24020020, text_addr + 0x431C);
		ClearCaches();
	}
}


//////////////////////////////////////////////////////////////

const u8 *rebootex_override = 0;
u32 rebootex_override_size = 0;
void sctrlHENSetRebootexOverride(void *rebootex, u32 size)
{
	rebootex_override = rebootex;
	rebootex_override_size = size;
}

int (* reboot_decompress)(u8 *dest, u32 destSize, const u8 *src, void *unk, void *unk2);

int LoadRebootex(u8 *dest, u32 destSize, const u8 *src, void *unk, void *unk2)
{
	RebootexConfigM33 *reboot_config = (void *)REBOOTEX_CONFIG;
	u8 *output = (u8 *)reboot_config;
	for (int i = 0; i < 0x100; i++)
	{
		output[i] = 0;
	}

	char *theiso = sctrlSEGetUmdFile();
	if (theiso)
	{
		strncpy(reboot_config->iso_filename, theiso, sizeof(reboot_config->iso_filename) - 1);
	}

	memcpy(reboot_config->config, &config, sizeof(reboot_config->config));
	reboot_config->iso_mode = bootfile;
	reboot_config->booted150 = testingtool;
	reboot_config->ram2 = ram2;
	reboot_config->ram9 = ram8;

	sceKernelGzipDecompress((void *)0x88fc0000, REBOOTEX_MAX_SIZE, rebootex_override ? rebootex_override : g_rebootex, 0);
	return reboot_decompress(dest, destSize, src, unk, unk2);
}

// loadexec differs between 04g and 05g in 5.70
#define LOADEXEC570(v04g, v05g) (sceKernelGetModel() == 4 ? (v05g) : (v04g))

void PatchLoadExec(u32 text_addr)
{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
	{
		MAKE_CALL(text_addr + 0x2768, LoadRebootex);
		_sw(0x3C0188FC, text_addr + 0x27AC);
		_sw(0x1000000B, text_addr + 0x1E74);
		_sw(0, text_addr + 0x1EB4);
		_sw(0x10000008, text_addr + 0x1460);
		_sw(0, text_addr + 0x1494);
	}
	else
#endif
	{
		MAKE_CALL(text_addr + 0x279C, LoadRebootex);
		_sw(0x3C0188FC, text_addr + 0x27E0);

		// Allow LoadExecVSH and ExitVSHVSH in whatever user level
		_sw(0x1000000B, text_addr + 0x1E6C);
		_sw(0, text_addr + 0x1EAC);
		_sw(0x10000008, text_addr + 0x1460);
		_sw(0, text_addr + 0x1494);
	}
#else
	MAKE_CALL(text_addr + FWOFS(0x27DC, FWOFS555(0x2898, 0x2900), LOADEXEC570(0x2BA8, 0x2DF4)), LoadRebootex);
	_sw(0x3C0188fc, text_addr + FWOFS(0x2820, FWOFS555(0x28DC, 0x2944), LOADEXEC570(0x2BF4, 0x2E40)));

	// Allow LoadExecVSH in whatever user level
	_sw(FWOFS(0x1000000b, 0x1000000b, 0x1000000c), text_addr + FWOFS(0x1EA8, FWOFS555(0x1F8C, 0x1FF4), LOADEXEC570(0x21E8, 0x243C)));
	_sw(0, text_addr + FWOFS(0x1EE8, FWOFS555(0x1FCC, 0x2034), LOADEXEC570(0x222C, 0x2480)));

	// Allow ExitVSHVSH in whatever user level
	_sw(0x10000008, text_addr + FWOFS(0x1494, FWOFS555(0x1550, 0x15B8), 0x1674));
	_sw(0, text_addr + FWOFS(0x14C8, FWOFS555(0x1584, 0x15EC), 0x16A8));
#endif

	reboot_decompress = (void *)(text_addr);
}

typedef struct  __attribute__((packed))
{
	u32 signature;
	u32 version;
	u32 fields_table_offs;
	u32 values_table_offs;
	int nitems;
} SFOHeader;

typedef struct __attribute__((packed))
{
	u16 field_offs;
	u8  unk;
	u8  type; // 0x2 -> string, 0x4 -> number
	u32 unk2;
	u32 unk3;
	u16 val_offs;
	u16 unk4;
} SFODir;

int (* CheckSfo)(char *sfo, SceSize size, void *gameinfo);

int CheckSfoPatched(char *sfo, SceSize size, void *gameinfo)
{
	int largememory = 0;

	if (ram2 == 0)
	{
		SFOHeader *header = (SFOHeader *)sfo;
		SFODir *entries = (SFODir *)(sfo+0x14);
		int i;

		for (i = 0; i < header->nitems; i++)
		{
			if (strcmp(sfo+header->fields_table_offs+entries[i].field_offs, "MEMSIZE") == 0)
			{
				memcpy(&largememory, sfo+header->values_table_offs+entries[i].val_offs, 4);
			}
		}

		if (largememory)
		{
			sctrlHENSetMemory(52, 0);
			int res = ApplyMemory();
			if (res < 0)
				return res;
		}
	}
	else
	{
		int res = ApplyMemory();
		ram2 = 0;
		if (res < 0)
			return res;
	}

	return CheckSfo(sfo, size, gameinfo);
}

void PatchInitLoadExecAndMediaSync(u32 text_addr)
{
	char *filename = sceKernelInitFileName();
	int clear = 0;

	if (filename)
	{
		if (strstr(filename, ".PBP"))
		{
			// Patch mediasync (avoid error 0x80120005 old sfo error)
			// Make return 0, move s0, zero
			_sw(0x00008021, text_addr + FWOFS(0x628, 0x68C, 0x6F0));

			// Avoid direct elf (no pbp) error (for eLoader plugin)
			// mov s0, zero
			_sw(0x00008021, text_addr + FWOFS(0x528, 0x58C, 0x5F0));

			if (sceKernelGetModel() != 0)
			{
				// Patch for slim large memory check
				MAKE_CALL(text_addr + FWOFS(0x61C, 0x680, 0x6E4), CheckSfoPatched);
				CheckSfo = (void *)(text_addr + FWOFS(0x860, 0x8C4, 0x9CC));
			}

			ClearCaches();

			clear = 1;
		}

		else if (strstr(filename, "disc") == filename)
		{
			char *theiso = sctrlSEGetUmdFile();

			if (theiso)
			{
				if (strncmp(theiso, "ms0:/", 5) == 0 || strncmp(theiso, "ef0:/", 5) == 0)
				{
					if (config.umdmode == MODE_UMD)
					{
						DoAnyUmd();
					}
					else if (config.umdmode == MODE_OE_LEGACY)
					{
						sceIoDelDrv("umd");
						sceIoAddDrv(getumd9660_driver());
						// Patch the error of no disc
						// Replace the disc check call
						_sw(0x34020000, text_addr + FWOFS(0x8C, 0x8C, 0x194));
					}
					if (config.umdmode != MODE_OE_LEGACY)
					{
						// Patch the error of diferent sfo?
						_sw(0x00008021, text_addr + FWOFS(0x94, 0x94, 0x1A0));
#if _PSP_FW_VERSION == 570
						// 5.70 branches on v0 instead of s0 (bgez zero)
						_sw(0x0401FFB7, text_addr + 0x19C);
#endif
					}
				}
				else
				{
					clear = 1;
				}
			}
		}
		else
		{
			clear = 1;
		}
	}
	else
	{
		clear = 1;
	}

	if (clear)
	{
		sctrlSESetUmdFile("");
		bootfile = 0;
	}

	SceModule *mod = sceKernelFindModuleByName("sceLoadExec");
	PatchLoadExec(mod->text_addr);

	PatchMesgLed();
	ClearCaches();
}

//////////////////////////////////////////////////

void *block;
int drivestat = SCE_UMD_READY | SCE_UMD_MEDIA_IN;
SceUID umdcallback;

void UmdCallback(int stat)
{
	if (umdcallback >= 0)
	{
		sceKernelNotifyCallback(umdcallback, stat);
	}
}

int sceUmdActivatePatched(const int mode, const char *aliasname)
{
	int k1 = pspSdkSetK1(0);
	sceIoAssign(aliasname, "umd0:", "isofs0:", IOASSIGN_RDONLY, NULL, 0);

	int report_callback = !(drivestat & SCE_UMD_READABLE);

	drivestat = SCE_UMD_READABLE | SCE_UMD_READY | SCE_UMD_MEDIA_IN;

	if (report_callback)
		UmdCallback(SCE_UMD_READABLE);

	pspSdkSetK1(k1);
	return 0;
}

int sceUmdDeactivatePatched(const int mode, const char *aliasname)
{
	int k1 = pspSdkSetK1(0);

	sceIoUnassign(aliasname);
	drivestat = SCE_UMD_MEDIA_IN | SCE_UMD_READY;
	UmdCallback(drivestat);
	pspSdkSetK1(k1);

	return 0;
}

int sceUmdGetDiscInfoPatched(SceUmdDiscInfo *disc_info)
{
	int k1 = pspSdkSetK1(0);

	disc_info->uiSize = 8;
	disc_info->uiMediaType = SCE_UMD_FMT_GAME;
	pspSdkSetK1(k1);

	return 0;
}

int sceUmdRegisterUMDCallBackPatched(SceUID cbid)
{
	int k1 = pspSdkSetK1(0);

	umdcallback = cbid;
	UmdCallback(drivestat);
	pspSdkSetK1(k1);

	return 0;
}

int sceUmdUnRegisterUMDCallBackPatched(SceUID cbid)
{
	int k1 = pspSdkSetK1(0);
	umdcallback = -1;
	pspSdkSetK1(k1);

	return 0;
}

int sceUmdGetDriveStatPatched()
{
	int k1 = pspSdkSetK1(0);
	int res = drivestat;
	pspSdkSetK1(k1);

	return res;
}

u32 FindUmdUserFunction(u32 nid)
{
	return FindProc("sceUmd_driver", "sceUmdUser", nid);
}

void PatchIsofsDriver(u32 text_addr)
{
	char *iso = sctrlSEGetUmdFile();

	if (iso)
	{
		if (strstr(iso, "ms0:/") == iso || strstr(iso, "ef0:/") == iso)
		{
			if (config.umdmode == MODE_OE_LEGACY)
			{
				// make module exit inmediately
				_sw(0x03E00008, text_addr + FWOFS(0x4328, 0x4328, 0x4324));
				_sw(0x24020001, text_addr + FWOFS(0x432C, 0x432C, 0x4328));

				ClearCaches();
			}
		}
	}
}

void PatchPower(u32 text_addr)
{
	u32 offset = FWOFS401(0xC30, FWOFS(0xCA8, 0xCA8, 0xCE0));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		offset = 0xC0C;
#endif
	_sw(0, text_addr + offset);

	ClearCaches();
}

void PatchWlan(u32 text_addr)
{
	u32 offset = FWOFS401(0x25A8, FWOFS(0x25F4, 0x25F4, 0x2678));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		offset = 0x25F4;
#endif
	_sw(0, text_addr + offset);
	ClearCaches();
}

void DoNoUmdPatches()
{
	REDIRECT_FUNCTION(FindUmdUserFunction(0xC6183D47), sceUmdActivatePatched);
	REDIRECT_FUNCTION(FindUmdUserFunction(0xE83742BA), sceUmdDeactivatePatched);
	REDIRECT_FUNCTION(FindUmdUserFunction(0x340B7686), sceUmdGetDiscInfoPatched);
	REDIRECT_FUNCTION(FindUmdUserFunction(0xAEE7404D), sceUmdRegisterUMDCallBackPatched);
	REDIRECT_FUNCTION(FindUmdUserFunction(0xBD2BDE07), sceUmdUnRegisterUMDCallBackPatched);
	MAKE_DUMMY_FUNCTION1(FindUmdUserFunction(0x46EBB729)); // sceUmdCheckMedium
	MAKE_DUMMY_FUNCTION0(FindUmdUserFunction(0x8EF08FCE)); // sceUmdWaitDriveStat
	MAKE_DUMMY_FUNCTION0(FindUmdUserFunction(0x56202973)); // sceUmdWaitDriveStatWithTimer
	MAKE_DUMMY_FUNCTION0(FindUmdUserFunction(0x4A9E5E29)); // sceUmdWaitDriveStatCB
	REDIRECT_FUNCTION(FindUmdUserFunction(0x6B4A146C), sceUmdGetDriveStatPatched);
	MAKE_DUMMY_FUNCTION0(FindUmdUserFunction(0x20628E6F)); // sceUmdGetErrorStat

	ClearCaches();
}

int sceChkregGetPsCodePatched(u8 *pscode)
{
	pscode[0] = 0x01;
	pscode[1] = 0x00;
	pscode[2] = config.fakeregion + 2;

	if (pscode[2] == 2)
		pscode[2] = 3;

	pscode[3] = 0x00;
	pscode[4] = 0x01;
	pscode[5] = 0x00;
	pscode[6] = 0x01;
	pscode[7] = 0x00;

	return 0;
}

void PatchChkreg()
{
	u32 pscode = FindProc("sceChkreg", "sceChkreg_driver", 0x59F8491D);

	if (pscode)
	{
		if (config.fakeregion)
		{
			REDIRECT_FUNCTION(pscode, sceChkregGetPsCodePatched);
		}
	}

	ClearCaches();
}

void SetSpeed(int cpu, int bus)
{
	if (cpu == 20  || cpu == 75 || cpu == 100 || cpu == 133 || cpu == 333 || cpu == 300 ||
		cpu == 266 || cpu == 222)
	{
		scePowerSetClockFrequency_k = (void *)FindPowerFunction(0x737486F2);
		scePowerSetClockFrequency_k(cpu, cpu, bus);

		if (sceKernelInitKeyConfig() != PSP_INIT_KEYCONFIG_VSH)
		{
			MAKE_DUMMY_FUNCTION0((u32)scePowerSetClockFrequency_k);
			MAKE_DUMMY_FUNCTION0((u32)FindPowerFunction(0x545A7F3C));
			MAKE_DUMMY_FUNCTION0((u32)FindPowerFunction(0xB8D7B3FB));
			MAKE_DUMMY_FUNCTION0((u32)FindPowerFunction(0x843FBF43));

			ClearCaches();
		}
	}
}

void sctrlHENSetSpeed(int cpu, int bus)
{
	scePowerSetClockFrequency_k = (void *)FindPowerFunction(0x545A7F3C);
	scePowerSetClockFrequency_k(cpu, cpu, bus);
}

static int connected = 0;
static int x = 0;

static SceUInt vtimer_handler(SceUID uid, SceInt64 a, SceInt64 b, void *param)
{
	// Note: using new nid for power_driver, old nid for power

	int (* batcharging)(void) = (void *)FindPowerFunction(0x1E490401);

	if (!batcharging())
	{
		if (connected == 1)
		{
			if (x)
			{
				int (* stop_charge)(int) = (void *)FindPowerDriverFunction(0x90285886);
				stop_charge(0);
			}

			x = !x;
			connected = 0;
			return 5000000;
		}

		else
		{
			int (* start_charge)(int) = (void *)FindPowerDriverFunction(0x733F973B);
			start_charge(1);
			connected = 1;

			return 15000000;
		}
	}

	return 2000000;
}

void OnImposeLoad(u32 text_addr)
{
	SceModule *mod = sceKernelFindModuleByName("sceChkreg");

	if (mod)
	{
		sctrlSEGetConfig((SEConfig *)&config);
		PatchChkreg();
	}

	if (sceKernelInitKeyConfig() == PSP_INIT_KEYCONFIG_GAME)
	{
		char *theiso = sctrlSEGetUmdFile();

		if (theiso)
		{
			if (strncmp(theiso, "ms0:/", 5) == 0 || strncmp(theiso, "ef0:/", 5) == 0)
			{
				if (config.umdmode == MODE_OE_LEGACY)
				{
					sceIoDelDrv("isofs");
					sceIoAddDrv(getisofs_driver());

					if (config.umdmode == MODE_OE_LEGACY)
					{
						DoNoUmdPatches();
					}

					sceIoAssign("disc0:", "umd0:", "isofs0:", IOASSIGN_RDONLY, NULL, 0);
				}
			}
		}
	}

	if (sceKernelGetModel() != 0 && config.usbcharge)
	{
		SceUID vtimer = sceKernelCreateVTimer("", NULL);

		if (vtimer >= 0)
		{
			sceKernelStartVTimer(vtimer);
			sceKernelSetVTimerHandlerWide(vtimer, 5000000, vtimer_handler, NULL);

			// Destroy calls to charge functions from usb.prx
			SceModule *mod = sceKernelFindModuleByName("sceUSB_Driver");
			if (mod)
			{
				u32 charge_start = FWOFS401(0x886C, FWOFS(0x8BA0, 0x8BA0, 0x9094));
				u32 charge_stop = FWOFS401(0x8874, FWOFS(0x8B90, 0x8B90, 0x908C));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
				if (sceKernelGetModel() == 2)
				{
					charge_start = 0x8BA0;
					charge_stop = 0x8B90;
				}
#endif
				MAKE_DUMMY_FUNCTION0(mod->text_addr + charge_start);
				MAKE_DUMMY_FUNCTION0(mod->text_addr + charge_stop);
				ClearCaches();
			}
		}
	}

	ClearCaches();
}

void OnSystemStatusIdle()
{
	int key = sceKernelInitKeyConfig();
	if (((config.fastms & MS_SPEED_VSH) && key == PSP_INIT_KEYCONFIG_VSH) ||
	    ((config.fastms & MS_SPEED_GAME) && key == PSP_INIT_KEYCONFIG_GAME) ||
	    ((config.fastms & MS_SPEED_POPS) && key == PSP_INIT_KEYCONFIG_POPS))
	{
		int result = msSpeedInit();
		if (result < 0)
			Kprintf("M33: Memory Stick speedup initialization failed: 0x%08X\n", result);
	}
	if (sceKernelBootFrom() == PSP_BOOT_DISC)
	{
		SetSpeed(config.umdisocpuspeed, config.umdisobusspeed);
	}
}

void sctrlHENLoadModuleOnReboot(char *module_after, void *buf, int size, int flags)
{
}

int sctrlHENIsTestingTool()
{
	return testingtool == 2;
}

void sctrlHENSetTestingTool(int tt)
{
	testingtool = tt ? 2 : 1;
}

