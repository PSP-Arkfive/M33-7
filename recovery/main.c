/*****************************************
 * Recovery				 *
 * 			by harleyg :)	 *
 *****************************************/

#include <pspkernel.h>
#include <pspsdk.h>
#include <psppower.h>
#include <psploadexec_kernel.h>
#include <pspsuspend.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "mydebug.h"
#include "menu.h"
#include "conf.h"
#include "display.h"
#include "recovery_usb.h"
#include "recovery_launch.h"
#include <pspreg.h>
#include <systemctrl.h>

PSP_MODULE_INFO("Recovery mode", 0x800, 1, 0);

#define printf myDebugScreenPrintf
#define RGB(r, g, b) (0xFF000000 | ((b)<<16) | ((g)<<8) | (r))
#define setTextColor myDebugScreenSetTextColor
#define setBackColor myDebugScreenSetBackColor
#define setXY myDebugScreenSetXY
#define delay sceKernelDelayThread
#define clearScreen myDebugScreenClear

SEConfigM33 config;
int configchanged = 0;
static SceUID recovery_thread_id = -1;
static SceUID recovery_exit_event = -1;

int get_registry_value(const char *dir, const char *name, unsigned int *val)
{
        int ret = 0;
        struct RegParam reg;
        REGHANDLE h;

        memset(&reg, 0, sizeof(reg));
        reg.regtype = 1;
        reg.namelen = strlen("/system");
        reg.unk2 = 1;
        reg.unk3 = 1;
        strcpy(reg.name, "/system");
        if(sceRegOpenRegistry(&reg, 2, &h) == 0)
        {
                REGHANDLE hd;
                if(!sceRegOpenCategory(h, dir, 2, &hd))
                {
                        REGHANDLE hk;
                        unsigned int type, size;

                        if(!sceRegGetKeyInfo(hd, name, &hk, &type, &size))
                        {
                                if(!sceRegGetKeyValue(hd, hk, val, 4))
                                {
                                        ret = 1;
                                        sceRegFlushCategory(hd);
                                }
                        }
                        sceRegCloseCategory(hd);
                }
                sceRegFlushRegistry(h);
                sceRegCloseRegistry(h);
        }

        return ret;
}

int set_registry_value(const char *dir, const char *name, unsigned int val)
{
        int ret = 0;
        struct RegParam reg;
        REGHANDLE h;

        memset(&reg, 0, sizeof(reg));
        reg.regtype = 1;
        reg.namelen = strlen("/system");
        reg.unk2 = 1;
        reg.unk3 = 1;
        strcpy(reg.name, "/system");
        if(sceRegOpenRegistry(&reg, 2, &h) == 0)
        {
                REGHANDLE hd;
                if(!sceRegOpenCategory(h, dir, 2, &hd))
                {
                        if(!sceRegSetKeyValue(hd, name, &val, 4))
                        {
                                ret = 1;
                                sceRegFlushCategory(hd);
                        }
						else
						{
							sceRegCreateKey(hd, name, REG_TYPE_INT, 4);
							sceRegSetKeyValue(hd, name, &val, 4);
							ret = 1;
                            sceRegFlushCategory(hd);
						}
                        sceRegCloseCategory(hd);
                }
                sceRegFlushRegistry(h);
                sceRegCloseRegistry(h);
        }

        return ret;
}

#if 0
int ReadLine(SceUID fd, char *str)
{
	char ch = 0;
	int n = 0;

	while (1)
	{
		if (sceIoRead(fd, &ch, 1) != 1)
			return n;

		if (ch < 0x20)
		{
			if (n != 0)
				return n;
		}
		else
		{
			*str++ = ch;
			n++;
		}
	}
}

char plugins[11][64];
char *plugins_p[16];
u8 plugcon[15];
int nvsh = 0, ngame = 0, npops = 0;
#endif

#define PROGRAM "ms0:/PSP/GAME/RECOVERY/EBOOT.PBP"

char hide[64], noumd[64], region[64];
char bootbin[128];
char vshspeed[64], umdspeed[64];
char button[50];

char *regions[14] =
{
	"Disabled",
	"Japan",
	"America",
	"Europe",
	"Korea",
	"United Kingdom",
	"Mexico",
	"Australia/New Zealand",
	"East",
	"Taiwan",
	"Russia",
	"China",
	"Debug Type I",
	"Debug Type II"
};

static void next_cpu_speed(int *cpu, int *bus)
{
	static const int speeds[] = { 0, 20, 75, 100, 133, 222, 266, 300, 333 };
	static const int buses[] = { 0, 10, 37, 50, 66, 111, 133, 150, 166 };
	int i;

	for (i = 0; i < (int)(sizeof(speeds) / sizeof(speeds[0])); i++)
	{
		if (*cpu == speeds[i])
		{
			i = (i + 1) % (sizeof(speeds) / sizeof(speeds[0]));
			*cpu = speeds[i];
			*bus = buses[i];
			return;
		}
	}

	*cpu = speeds[0];
	*bus = buses[0];
}

static void not_implemented(void)
{
	printf(" > not implemented yet");
	delay(1500000);
}

static int recovery_thread(SceSize args, void *argp) {
	(void)args;
	(void)argp;
	myDebugScreenInit();
	char *items[] = { "Toggle USB", "Configuration -> ", "Run program at /PSP/GAME/RECOVERY/EBOOT.PBP", "Advanced -> ", "CPU Speed ->", "Plugins ->", "Registry hacks ->", "Exit", 0 };
	char *mainmsg = "\nM33 Recovery mode\nMain menu";
	char *advitems[] = { "Back", "Advanced configuration ->", "Toggle USB (flash0)", "Toggle USB (flash1)", "Toggle USB (flash2)", "Toggle USB (flash3)", "Format flash1 and reset settings" };
	char *advmsg = "\nM33 Recovery Mode\nAdvanced";
	char *conitems[] = { "Back", "", "", "Game folder homebrew", "Autorun program at /PSP/GAME/BOOT/EBOOT.PBP", "", "", "", "", "Use M33 network update", "", "", "XMB plugins", "GAME plugins", "POPS plugins", "" };
	char *conmsg = "\nM33 Recovery mode\nConfiguration";
	char *adconitems[] = { "Back", "Plain modules in UMD/ISO", "" };
	char *speeditems[] = { "Back", "", "" };
	char *regitems[] = { "Back", "", "Activate WMA", "Activate Flash Player" };
	int p = 1, u, o;
	int oldselection;

	myDebugScreenSetBackColor(RGB(0, 0, 0));
	while(p) 
	{
		clearScreen();
		int result;
		result = doMenu(items, 8, 0, mainmsg, 0, 7);
		if(result == 0) {
			int was_active = recovery_usb_active();
			int usb_result = recovery_usb_toggle();
			if (usb_result < 0)
				printf(" > USB %s: 0x%08X", recovery_usb_error_step(), (unsigned int)usb_result);
			else
				printf(was_active ? " > USB disabled" : " > USB enabled");
			delay(1500000);
		}
		else if(result == 3) 
		{
			u = 1;
			
			while(u) 
			{
				clearScreen();
				result = doMenu(advitems, 7, 0, advmsg, 2, 7);
				
				if(result == 0 || result == -1)
				{ 
					int usb_result = recovery_usb_stop();
					if (usb_result < 0)
					{
						printf(" > USB %s: 0x%08X", recovery_usb_error_step(), (unsigned int)usb_result);
						delay(1500000);
						continue;
					}
					printf(" > Back...");
					delay(1000000); 
					u = 0; 
				}

				else if (result >= 2 && result <= 6)
				{
					not_implemented();
				}

				else if (result == 1)
				{
					while (1)
					{
						clearScreen();
						
						if (!configchanged)
						{
							if (SE_GetConfig(&config) < 0)
							{
								printf(" > Cannot read M33 configuration");
								delay(1500000);
								break;
							}
						}

						sprintf(bootbin, "Execute BOOT.BIN in UMD/ISO (currently: %s)", config.executebootbin ? "Enabled" : "Disabled");
						adconitems[2] = bootbin;

						result = doMenu(adconitems, 3, 0, "\nM33 Recovery Mode\nAdvanced configuration", 2, 7);

						if(result == 0 || result == -1) { printf(" > Back..."); delay(1000000); break; }

						if (result == 1)
							not_implemented();
						else if (result == 2)
						{
							config.executebootbin = !config.executebootbin;
							configchanged = 1;
							printf(" > Execute BOOT.BIN in UMD/ISO: %s", config.executebootbin ? "Enabled" : "Disabled");
							delay(1100000);
						}

						scePowerTick(0);
					}
				}

				scePowerTick(0);
			}
		}
		else if(result == 1) 
		{
			o = 1;
			oldselection = 0;

			while(o) 
			{
				char skip[96], vshmenu[64], usbdevice[64], pictures[64], charge[64], version[64];
				const char *usb_devices[] = { "Memory Stick", "Flash 0", "Flash 1", "Flash 2", "Flash 3", "UMD Disc" };

				clearScreen();
				if (!configchanged)
				{
					if (SE_GetConfig(&config) < 0)
					{
						printf(" > Cannot read M33 configuration");
						delay(1500000);
						break;
					}
				}

				sprintf(skip, "Skip SCE logo (currently: %s)", config.skiplogo ? "Enabled" : "Disabled");
				sprintf(hide, "Hide corrupt icons (currently: %s)", config.hidecorrupt ? "Enabled" : "Disabled");
				const char *umd_modes[] = { "Normal", "OE isofs", "M33 driver", "Sony NP9660" };
				sprintf(noumd, "UMD ISO mode (currently: %s)",
					config.umdmode >= MODE_UMD && config.umdmode <= MODE_NP9660 ? umd_modes[config.umdmode] : "Unknown");
				sprintf(region, "Fake region (currently: %s)",
					config.fakeregion >= 0 && config.fakeregion <= 13 ? regions[config.fakeregion] : "Unknown");

				conitems[1] = skip;
				conitems[2] = hide;
				sprintf(vshmenu, "Use VshMenu (currently: %s)", config.novshmenu ? "Disabled" : "Enabled");
				sprintf(usbdevice, "XMB USB Device (currently: %s)",
					config.usbdevice >= 0 && config.usbdevice <= 5 ? usb_devices[config.usbdevice] : "Unknown");
				sprintf(pictures, "Hide PIC0/PIC1 (currently: %s)", config.hidepics ? "Enabled" : "Disabled");
				sprintf(charge, "USB charging (PSP-2000+) (currently: %s)", config.usbcharge ? "Enabled" : "Disabled");
				sprintf(version, "Use version.txt (currently: %s)", config.versiontxt ? "Enabled" : "Disabled");
				conitems[5] = noumd;
				conitems[6] = region;
				conitems[7] = vshmenu;
				conitems[8] = usbdevice;
				conitems[10] = pictures;
				conitems[11] = charge;
				conitems[15] = version;

				result = doMenu(conitems, sizeof(conitems)/sizeof(conitems[0]), oldselection, conmsg, 2, 7);
				
				if(result == 0 || result == -1) { printf(" > Back..."); delay(1000000); o = 0; }
				else if(result == 1) 
				{ 
					config.skiplogo = !config.skiplogo;
					configchanged = 1;
					printf(" > Skip SCE logo: %s", (config.skiplogo) ? "Enabled" : "Disabled");
					delay(1100000); 
				}
				else if(result == 2) 
				{ 
					config.hidecorrupt = !config.hidecorrupt;
					configchanged = 1;
					printf(" > Hide corrupt icons: %s", (config.hidecorrupt) ? "Enabled" : "Disabled"); 
					delay(1100000); 
				}
				else if (result == 5)
				{
					if (config.umdmode == MODE_UMD)
						config.umdmode = MODE_MARCH33;
					else if (config.umdmode == MODE_MARCH33)
						config.umdmode = MODE_NP9660;
					else if (config.umdmode == MODE_NP9660)
						config.umdmode = MODE_OE_LEGACY;
					else
						config.umdmode = MODE_UMD;
					configchanged = 1;
					printf(" > UMD ISO mode: %s", umd_modes[config.umdmode]);
					delay(1100000);
				}
				else if (result == 6)
				{
					if (config.fakeregion < 0 || config.fakeregion >= 13)
						config.fakeregion = 0;
					else
						config.fakeregion++;
					configchanged = 1;
					delay(300000);
				}
				else if (result == 7)
				{
					config.novshmenu = !config.novshmenu;
					configchanged = 1;
				}
				else if (result == 8)
				{
					config.usbdevice = config.usbdevice >= 0 && config.usbdevice < 5 ? config.usbdevice + 1 : 0;
					configchanged = 1;
				}
				else if (result == 10)
				{
					config.hidepics = !config.hidepics;
					configchanged = 1;
				}
				else if (result == 11)
				{
					config.usbcharge = !config.usbcharge;
					configchanged = 1;
				}
				else if (result == 15)
				{
					config.versiontxt = !config.versiontxt;
					configchanged = 1;
				}
				else if (result == 3 || result == 4 || result == 9 ||
				         (result >= 12 && result <= 14))
				{
					not_implemented();
				}
				if (result > 0)
					oldselection = result;

				scePowerTick(0);
			}
		}

		else if (result == 2)
		{
			struct SceKernelLoadExecVSHParam param;

			pspSdkLoadStartModule("flash0:/kd/systemctrl.prx", PSP_MEMORY_PARTITION_KERNEL);

			memset(&param, 0, sizeof(param));
			
			param.size = sizeof(param);
			param.args = strlen(PROGRAM)+1;
			param.argp = PROGRAM;
			param.key = "updater";

			sctrlKernelLoadExecVSHMs1(PROGRAM, &param);
		}

		else if (result == 4)
		{
			oldselection = 0;
			
			while (1)
			{			
				clearScreen();

				if (!configchanged)
				{
					if (SE_GetConfig(&config) < 0)
					{
						printf(" > Cannot read M33 configuration");
						delay(1500000);
						break;
					}
				}

				sprintf(vshspeed, "Speed in XMB (currently: %d)", config.vshcpuspeed);
				sprintf(umdspeed, "Speed in UMD/ISO (currently: %d)", config.umdisocpuspeed);
				
				if (config.vshcpuspeed == 0)
				{
					strcpy(vshspeed+strlen(vshspeed)-2, "Default)");
				}
				
				if (config.umdisocpuspeed == 0)
				{
					strcpy(umdspeed+strlen(umdspeed)-2, "Default)");
				}

				speeditems[1] = vshspeed;
				speeditems[2] = umdspeed;				

				result = doMenu(speeditems, 3, oldselection, "\nM33 Recovery mode\nCPU Speed", 2, 7);

				if (result > 0)
				{
					if (!configchanged)
						configchanged = 1;
				}

				if(result == 0 || result == -1)
				{
					printf(" > Back..."); 
					delay(1000000); 
					break; 
				}

				else if (result == 1)
				{
					next_cpu_speed(&config.vshcpuspeed, &config.vshbusspeed);

					sprintf(vshspeed, "Speed in XMB: %d", config.vshcpuspeed);
					if (config.vshcpuspeed == 0)
					{
						strcpy(vshspeed+strlen(vshspeed)-1, "Default");
					}
					printf("%s", vshspeed);
					oldselection = 1;
					delay(1100000);
				}
				
				else if (result == 2)
				{
					next_cpu_speed(&config.umdisocpuspeed, &config.umdisobusspeed);

					sprintf(umdspeed, "Speed in UMD/ISO: %d", config.umdisocpuspeed);
					if (config.umdisocpuspeed == 0)
					{
						strcpy(umdspeed+strlen(umdspeed)-1, "Default");
					}
					printf("%s", umdspeed);
					oldselection = 2;
					delay(1100000);
				}

				scePowerTick(0);
			}

		}

		if (result == 5)
		{
#if 0
			/* Legacy conf.bin state is not consumed by the M33-7 plugin loader. */
			while (1)
			{
				clearScreen();

				SceUID fd;
				int i;
				char *p;

				ngame = 0;
				nvsh = 0;
				npops = 0;

				memset(plugcon, 0, 15);

				fd = sceIoOpen("ms0:/seplugins/conf.bin", PSP_O_RDONLY, 0777);
				sceIoRead(fd, plugcon, 15);
				sceIoClose(fd);

				memset(plugins, 0, sizeof(plugins));

				fd = sceIoOpen("ms0:/seplugins/vsh.txt", PSP_O_RDONLY, 0777);
				if (fd >= 0)
				{
					for (i = 0; i < 5; i++)
					{
						if (ReadLine(fd, plugins[i+1]) > 0)
						{
							p = strrchr(plugins[i+1], '/');
							if (p)
							{
								strcpy(plugins[i+1], p+1);
							}

							strcat(plugins[i+1], " [VSH]");
							nvsh++;
						}
						else
						{
							break;
						}
					}

					sceIoClose(fd);
				}

				fd = sceIoOpen("ms0:/seplugins/game.txt", PSP_O_RDONLY, 0777);
				if (fd >= 0)
				{
					for (i = 0; i < 5; i++)
					{
						if (ReadLine(fd, plugins[i+nvsh+1]) > 0)
						{
							p = strrchr(plugins[i+nvsh+1], '/');
							if (p)
							{
								strcpy(plugins[i+nvsh+1], p+1);
							}

							strcat(plugins[i+nvsh+1], " [GAME]");
							ngame++;
						}
						else
						{
							break;
						}
					}

					sceIoClose(fd);
				}

				fd = sceIoOpen("ms0:/seplugins/pops.txt", PSP_O_RDONLY, 0777);
				if (fd >= 0)
				{
					for (i = 0; i < 5; i++)
					{
						if (ReadLine(fd, plugins[i+nvsh+ngame+1]) > 0)
						{
							p = strrchr(plugins[i+nvsh+ngame+1], '/');
							if (p)
							{
								strcpy(plugins[i+nvsh+ngame+1], p+1);
							}

							strcat(plugins[i+nvsh+ngame+1], " [POPS]");
							npops++;
						}
						else
						{
							break;
						}
					}

					sceIoClose(fd);
				}

				strcpy(plugins[0], "Back");

				for (i = 0; i < (ngame+nvsh+npops+1); i++)
				{
					if (i != 0)
						strcat(plugins[i], (plugcon[i-1]) ? " (Enabled) " : " (Disabled)");

					plugins_p[i] = plugins[i];
				}

				result = doMenu(plugins_p, ngame+nvsh+npops+1, 0, "Plugins", 2, 7);

				if(result == 0) { printf(" > Back..."); delay(1000000); break; }
				else if (result != -1)
				{
					char str[256];

					strcpy(str, plugins_p[result]);
					str[strlen(str)-11] = 0;

					plugcon[result-1] = !plugcon[result-1];

					if (plugcon[result-1])
						strcat(str, ": Enabled");
					else
						strcat(str, ": Disabled");

					printf(str);
					SceUID fd = sceIoOpen("ms0:/seplugins/conf.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);

					sceIoWrite(fd, plugcon, sizeof(plugcon));
					sceIoClose(fd);
					delay(900000);
				}

				scePowerTick(0);
			}
#endif
			not_implemented();
		}

		else if (result == 6)
		{
			while (1)
			{
				unsigned int value = 0;

				clearScreen();

				strcpy(button, "Button assign (currently ");

				get_registry_value("/CONFIG/SYSTEM/XMB", "button_assign", &value); 

				if (value == 0)
				{
					strcat(button, "O is enter)");
				}
				else
				{
					strcat(button, "X is enter)");
				}

				regitems[1] = button;

				result = doMenu(regitems, 4, 0, "\nM33 Recovery mode\nRegistry Hacks", 2, 7);

				if(result == 0) 
				{ 
					printf(" > Back..."); 
					delay(800000); 
					break;
				}
				else if (result == 1)
				{
					value = !value;
					set_registry_value("/CONFIG/SYSTEM/XMB", "button_assign", value); 
					
					strcpy(button, " > Button assign: ");
					if (value == 0)
					{
						strcat(button, "O is enter");
					}
					else
					{
						strcat(button, "X is enter");
					}

					printf("%s", button);
					
					delay(1000000);
				}
				else if (result == 2)
				{
					get_registry_value("/CONFIG/MUSIC", "wma_play", &value);
					
					if (value == 1)
					{
						printf("WMA was already activated.");
					}
					else
					{
						printf("Activating WMA...\n");
						set_registry_value("/CONFIG/MUSIC", "wma_play", 1);
					}

					delay(1000000);
				}
				else if (result == 3)
				{
					get_registry_value("/CONFIG/BROWSER", "flash_activated", &value);

					if (value == 1)
					{
						printf("Flash player was already activated.\n");
					}
					else
					{
						printf("Activating Flash Player...");
						set_registry_value("/CONFIG/BROWSER", "flash_activated", 1);
						set_registry_value("/CONFIG/BROWSER", "flash_play", 1);
					}

					delay(1000000);
				}

				scePowerTick(0);
			}
		}

		else if(result == 7) 
		{ 
			if (recovery_usb_active())
			{
				printf(" > Disable USB before exiting");
				delay(1500000);
				continue;
			}
			printf(" > Exiting recovery"); 
			delay(700000); 
			
			if (configchanged && SE_SetConfig(&config) < 0)
			{
				printf(" > Cannot save M33 configuration");
				delay(1500000);
				continue;
			}
			
			if (recovery_exit_event >= 0)
			{
				int result = sceKernelSetEventFlag(recovery_exit_event,
					RECOVERY_EVENT_EXIT | (configchanged ? RECOVERY_EVENT_CONFIG_CHANGED : 0));
				if (result < 0)
				{
					printf(" > Cannot return to XMB: 0x%08X", (unsigned int)result);
					delay(1500000);
					continue;
				}
				return 0;
			}
			sceKernelExitGame(); 
		}

		scePowerTick(0);
	}
	return 0;
}

int module_start(SceSize args, void *argp)
{
	SceUID thread;
	int result;

	result = recovery_take_display(args, argp);
	if (result < 0)
		return result;
	if (args == sizeof(RecoveryVshArgs) && argp &&
	    memcmp(((RecoveryVshArgs *)argp)->magic, RECOVERY_VSH_ARG, sizeof(RECOVERY_VSH_ARG)) == 0)
		recovery_exit_event = ((RecoveryVshArgs *)argp)->exit_event;
	thread = sceKernelCreateThread("RecoveryThread", recovery_thread, 0x18, 0x4000, 0, NULL);
	if (thread < 0)
	{
		recovery_release_display();
		return thread;
	}
	result = sceKernelStartThread(thread, args, argp);
	if (result < 0)
	{
		sceKernelDeleteThread(thread);
		recovery_release_display();
	}
	else
		recovery_thread_id = thread;
	return result;
}

int module_stop(SceSize args, void *argp)
{
	SceUInt timeout = 2000000;
	int result;
	(void)args;
	(void)argp;

	if (recovery_thread_id >= 0)
	{
		result = sceKernelWaitThreadEnd(recovery_thread_id, &timeout);
		if (result < 0)
			return result;
	}
	result = recovery_release_display();
	if (result < 0)
		return result;
	if (recovery_thread_id >= 0)
	{
		result = sceKernelDeleteThread(recovery_thread_id);
		if (result < 0)
			return result;
		recovery_thread_id = -1;
	}
	return 0;
}

