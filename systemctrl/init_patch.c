#include <pspsdk.h>
#include <fwoffsets.h>
#include <pspkernel.h>
#include <psperror.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <systemctrl_m33.h>
#include <plugin_list.h>

#include <stdio.h>
#include <string.h>
#include <oe_malloc.h>

#include <main.h>

static int plugindone = 0;
extern SEConfigM33 config;
InitControl initcontrol;
SceUID evflag;
int ms_status;

int LoadStartModule(char *module)
{
	SceUID mod = sceKernelLoadModule(module, 0, NULL);

	if (mod < 0)
		return mod;

	return sceKernelStartModule(mod, strlen(module)+1, module, NULL, NULL);
}

static void loadPluginList(const char *file, char *buffer)
{
	SceUID fd = sceIoOpen(file, PSP_O_RDONLY, 0);
	int size = 0, result;
	if (fd < 0)
	{
		if (fd != (int)SCE_ERROR_ERRNO_ENOENT && fd != (int)SCE_ERROR_ERRNO_ENODEV)
			Kprintf("M33: Cannot open plugin list %s: 0x%08X\n", file, fd);
		return;
	}
	while (size < PLUGIN_LIST_MAX_SIZE + 1)
	{
		result = sceIoRead(fd, buffer + size, PLUGIN_LIST_MAX_SIZE + 1 - size);
		if (result <= 0)
			break;
		size += result;
	}
	int close_result = sceIoClose(fd);
	if (result < 0 || close_result < 0 || size > PLUGIN_LIST_MAX_SIZE)
	{
		Kprintf("M33: Cannot read plugin list %s: 0x%08X\n", file,
		        result < 0 ? result : close_result < 0 ? close_result : size);
		return;
	}

	int offset = 0;
	PluginLine entry;
	while ((result = pluginListNext(buffer, size, &offset, &entry)) != 0)
	{
		if (result < 0)
		{
			Kprintf("M33: Invalid plugin entry in %s\n", file);
			continue;
		}
		if (entry.enabled)
		{
			char path[PLUGIN_PATH_MAX];
			memcpy(path, buffer + entry.path_start, entry.path_length);
			path[entry.path_length] = 0;
			result = LoadStartModule(path);
			if (result < 0)
				Kprintf("M33: Cannot load plugin %s: 0x%08X\n", path, result);
		}
	}
}

int Ms_Callback(u32 a0, int status)
{
	ms_status = status;
	sceKernelSetEventFlag(evflag, 1);

	return 0;
}

int sceKernelStartModulePatched(SceUID modid, SceSize argsize, void *argp, int *status, SceKernelSMOption *option)
{
	SceModule *mod = sceKernelFindModuleByUID(modid);
	SceUID fpl = -1;
	u32 *vshmain_args = NULL;
	char *plug_buf = NULL;
	int res;

	if (mod != NULL)
	{
		//Kprintf(mod->modname);
		if (strcmp(mod->modname, "vsh_module") == 0)
		{
			if (sceKernelInitKeyConfig() == PSP_INIT_KEYCONFIG_VSH)
			{
					if (config.skiplogo)
					{
						SceSize size = argsize > 0x400 ? argsize : 0x400;
						if (argsize && !argp)
							Kprintf("M33: Cannot preserve missing VSH arguments\n");
						else if ((vshmain_args = (u32 *)oe_malloc(size)) == NULL)
							Kprintf("M33: Cannot allocate VSH arguments\n");
						else
						{
							memset(vshmain_args, 0, size);
							if (argsize)
								memcpy(vshmain_args, argp, argsize);
							vshmain_args[0/4] = size;
							vshmain_args[4/4] = 0x20;
							vshmain_args[0x40/4] = 1;
							vshmain_args[0x280/4] = 1;
							vshmain_args[0x284/4] = 0x40003;

							argsize = size;
							argp = vshmain_args;
						}
					}
			}
		}

		else if (!plugindone)
		{
			char *waitmodule;

			if (sceKernelFindModuleByName("sceNp9660_driver"))
			{
				ms_status = 1;
			}


			if (sceKernelInitKeyConfig() == PSP_INIT_KEYCONFIG_POPS)
			{
				waitmodule = "sceIoFilemgrDNAS";
			}
			else
			{
				waitmodule = "sceMediaSync";
			}

			if (sceKernelFindModuleByName(waitmodule))
			{
				plugindone = 1;
				int initmode = sceKernelInitKeyConfig();
				const char *ms_list = NULL;
				const char *ef_list = NULL;

				if (initmode == PSP_INIT_KEYCONFIG_VSH && !sceKernelFindModuleByName("scePspNpDrm_Driver"))
				{
					goto START_MODULE;
				}

				if (initmode == PSP_INIT_KEYCONFIG_VSH && !config.xmbplugins)
				{
					ms_list = "ms0:/seplugins/vsh.txt";
					ef_list = "ef0:/seplugins/vsh.txt";
				}
				else if (initmode == PSP_INIT_KEYCONFIG_GAME && !config.gameplugins)
				{
					ms_list = "ms0:/seplugins/game.txt";
					ef_list = "ef0:/seplugins/game.txt";
				}
				else if (initmode == PSP_INIT_KEYCONFIG_POPS && !config.popsplugins)
				{
					ms_list = "ms0:/seplugins/pops.txt";
					ef_list = "ef0:/seplugins/pops.txt";
				}
				if (!ms_list)
					goto START_MODULE;

				if (!ms_status)
				{
					int out;
					if (sceIoDevctl("mscmhc0:", 0x02025806, NULL, 0, &out, sizeof(out)) >= 0)
					{
						if (out == 1)
						{
							evflag = sceKernelCreateEventFlag("", 0, 0, NULL);
							SceUID cb = sceKernelCreateCallback("", (void *)Ms_Callback, NULL);

							if (sceIoDevctl("fatms0:", 0x02415821, &cb, 4, NULL, 0) >= 0)
							{
								sceKernelWaitEventFlagCB(evflag, 1, 0x11, NULL, NULL);
								sceIoDevctl("fatms0:", 0x02415822, &cb, 4, NULL, 0);
							}

							sceKernelDeleteCallback(cb);
							sceKernelDeleteEventFlag(evflag);
						}
					}
				}

				if (!ms_status && sceKernelGetModel() != 4)
				{
					goto START_MODULE;
				}

				fpl = sceKernelCreateFpl("", PSP_MEMORY_PARTITION_KERNEL, 0, PLUGIN_LIST_MAX_SIZE + 1, 1, NULL);
				if (fpl < 0)
				{
					Kprintf("M33: Cannot create plugin buffer: 0x%08X\n", fpl);
					goto START_MODULE;
				}
				res = sceKernelAllocateFpl(fpl, (void *)&plug_buf, NULL);
				if (res < 0)
				{
					Kprintf("M33: Cannot allocate plugin buffer: 0x%08X\n", res);
					sceKernelDeleteFpl(fpl);
					fpl = -1;
					goto START_MODULE;
				}
				if (ms_status)
					loadPluginList(ms_list, plug_buf);
				if (sceKernelGetModel() == 4)
					loadPluginList(ef_list, plug_buf);
			}
		}
	}

START_MODULE:

	res = sceKernelStartModule(modid, argsize, argp, status, option);

	if (vshmain_args)
	{
		oe_free(vshmain_args);
	}

	if (plug_buf)
	{
		sceKernelFreeFpl(fpl, plug_buf);
		sceKernelDeleteFpl(fpl);
	}

	return res;
}

int sctrlKernelSetInitApitype(int apitype)
{
	int k1 = pspSdkSetK1(0);
	int prev = sceKernelInitApitype();

	*initcontrol.apitype = apitype;

	pspSdkSetK1(k1);
	return prev;
}

int sctrlKernelSetInitFileName(char *filename)
{
	int k1 = pspSdkSetK1(0);

	*initcontrol.filename = filename;

	pspSdkSetK1(k1);
	return 0;
}

int sctrlKernelSetInitMode(int mode)
{
	int k1 = pspSdkSetK1(0);
	int prev = sceKernelInitKeyConfig();

	*initcontrol.mode = mode;

	pspSdkSetK1(k1);
	return prev;
}

int sctrlHENRegisterHomebrewLoader(void *func)
{
	u32 offset = FWOFS401(0x1B18, FWOFS(0x1B18, 0x1B38, 0x1D70));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		offset = 0x1B28;
#endif
	MAKE_JUMP(initcontrol.text_addr + offset, (u32) func);
	ClearCaches();

	return 0;
}

InitControl *sctrlHENGetInitControl()
{
	return &initcontrol;
}

void sctrlHENTakeInitControl(int (* ictrl)(InitControl *))
{
	u32 addr = initcontrol.text_addr + FWOFS401(0xCB8, FWOFS(0xCB8, 0xCB8, 0x1790));
	u16 high = addr >> 16;
	u16 low = addr & 0xFFFF;

	// lui ra, high
	_sw(0x3c1f0000 | high, initcontrol.text_addr + FWOFS401(0xC30, FWOFS(0xC30, 0xC30, 0x16C0)));
	// ori ra, ra, low
	_sw(0x37ff0000 | low, initcontrol.text_addr + FWOFS401(0xC34, FWOFS(0xC34, 0xC34, 0x16C4)));

	high = ((u32) &initcontrol) >> 16;
	low  = ((u32) &initcontrol) & 0xFFFF;

	// lui a0, high
	_sw(0x3c040000 | high, initcontrol.text_addr + FWOFS401(0xC38, FWOFS(0xC38, 0xC38, 0x16C8)));
	MAKE_JUMP(initcontrol.text_addr + FWOFS401(0xC3C, FWOFS(0xC3C, 0xC3C, 0x16CC)), ictrl);
	// ori a0, a0, low
	_sw(0x34840000 | low, initcontrol.text_addr + FWOFS401(0xC40, FWOFS(0xC40, 0xC40, 0x16D0)));

	initcontrol.bootinfo->nextmodule++;

	ClearCaches();
}

int PatchInit(int (* module_bootstart)(SceSize, BootInfo *), BootInfo *bootinfo)
{
	u32 text_addr = ((u32)module_bootstart) - 0xD0;
	u32 start_module_offset = FWOFS401(0x1AF8, FWOFS(0x1B20, 0x1B40, 0x1DA0));
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
		start_module_offset = 0x1B00;
#endif

	memset(&initcontrol, 0, sizeof(InitControl));

	initcontrol.text_addr = text_addr;
	initcontrol.bootinfo = bootinfo;
	initcontrol.apitype = (int *)(text_addr + FWOFS401(0x22B0, FWOFS(0x22B0, 0x23B0, 0x2680)));
	initcontrol.filename = (char **)(text_addr + FWOFS401(0x22D4, FWOFS(0x22D4, 0x23D4, 0x26A4)));
	initcontrol.mode = (int *)(text_addr + FWOFS401(0x2424, FWOFS(0x2424, 0x2524, 0x2800)));
	initcontrol.powerlock_count = (int *)(text_addr + FWOFS401(0x2428, FWOFS(0x2428, 0x2528, 0x2804)));
	initcontrol.FreeUnkParamAndModuleInfo = (void *)(text_addr + FWOFS401(0x154C, FWOFS(0x154C, 0x154C, 0x558)));
	initcontrol.FreeParamsAndBootInfo = (void *)(text_addr + FWOFS401(0x164C, FWOFS(0x164C, 0x164C, 0x640)));
	initcontrol.ProcessCallbacks = (void *)(text_addr + FWOFS401(0x13D4, FWOFS(0x13D4, 0x13D4, 0x338)));

	MAKE_JUMP(text_addr + start_module_offset, sceKernelStartModulePatched);
	ClearCaches();

	return module_bootstart(4, bootinfo);

}

