#include <pspsdk.h>
#include <pspuser.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspkerror.h>

#include <stdio.h>
#include <string.h>

#include <systemctrl.h>
#include <systemctrl_se.h>
#include <vshctrl.h>
#include <kubridge.h>

#include "videoiso.h"
#include "blit.h"
#include "recovery_launch.h"

PSP_MODULE_INFO("VshCtrlSatelite", 0, 1, 0);
const int module_sdk_version = 0x03080110;

int menu_setup(SEConfigM33 *conf, VideoIso *isos, int nisos, int *sel);

#define ALL_ALLOW    (PSP_CTRL_UP|PSP_CTRL_RIGHT|PSP_CTRL_DOWN|PSP_CTRL_LEFT)
#define ALL_BUTTON   (PSP_CTRL_TRIANGLE|PSP_CTRL_CIRCLE|PSP_CTRL_CROSS|PSP_CTRL_SQUARE)
#define ALL_TRIGGER  (PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER)
#define ALL_FUNCTION (PSP_CTRL_SELECT|PSP_CTRL_START|PSP_CTRL_HOME|PSP_CTRL_HOLD|PSP_CTRL_NOTE)
#define ALL_CTRL     (ALL_ALLOW|ALL_BUTTON|ALL_TRIGGER|ALL_FUNCTION)

static SceUID thid;
static int stopit = 0;
static SceCtrlData ctrl_pad;
static u32 cur_buttons = 0;
static int menu_mode=0;

static SEConfigM33 config;

static char videoiso_sel[128];
static VideoIso *videoisos;
static int nvideoisos;
static int selected=-1;

static int inited = 0;

extern char buf[192];
extern int configchanged;
extern int pwidth;

int menu_setup(SEConfigM33 *conf, VideoIso *isos, int nisos, int *sel);
int menu_ctrl(u32 buttons,u32 button_on);
int menu_draw(void);

int CtrlHooked(SceCtrlData *pad_data, int count)
{
	u32 buttons;
	u32 pressed;
	int i;

	memcpy(&ctrl_pad, pad_data, sizeof(ctrl_pad));

	buttons     = ctrl_pad.Buttons;
	pressed     = ~cur_buttons & buttons;
	cur_buttons = buttons;

	if (menu_mode == 1 && inited == 2 && pressed)
	{
		int res = menu_ctrl(buttons, pressed);

		if (res == 0)
			menu_mode = 2;
		else if (res == -1)
			menu_mode = 3;
		else if (res == -2)
			menu_mode = 4;
		else if (res == -3)
			menu_mode = 5;
	}

	for (i = 0; i < count; i++)
	{
		pad_data[i].Buttons &= ~(
		PSP_CTRL_SELECT|PSP_CTRL_START|
		PSP_CTRL_UP|PSP_CTRL_RIGHT|PSP_CTRL_DOWN|PSP_CTRL_LEFT|
		PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER|
		PSP_CTRL_TRIANGLE|PSP_CTRL_CIRCLE|PSP_CTRL_CROSS|PSP_CTRL_SQUARE|
		PSP_CTRL_HOME|PSP_CTRL_NOTE);
	}

	return 0;
}

static void button_func(void)
{
	if (menu_mode == 0)
	{
		if ((cur_buttons & PSP_CTRL_SELECT) == 0)
		{
			menu_mode = 1;
		}
	}
	else if (menu_mode == 1)
	{
		if (!inited)
		{
			int i;

			GetVideoIsos(&videoisos, &nvideoisos);

			for (i = 0; i < nvideoisos; i++)
			{
				if (memcmp(videoiso_sel, videoisos[i].filename, strlen(videoisos[i].filename)) == 0)
				{
					selected = i;
					break;
				}
			}

			inited = 1;
		}
	}
	else if (menu_mode == 2)
	{
		if((cur_buttons & ALL_CTRL) == 0)
		{
			menu_mode = 0;
			stopit = 1;
		}
	}

	else if (menu_mode == 3)
	{
		if((cur_buttons & ALL_CTRL) == 0)
		{
			menu_mode = 0;
			stopit = 2;
		}
	}

	else if (menu_mode == 4)
	{
		if((cur_buttons & ALL_CTRL) == 0)
		{
			menu_mode = 0;
			stopit = 3;
		}
	}
	else if (menu_mode == 5)
	{
		if ((cur_buttons & ALL_CTRL) == 0)
		{
			menu_mode = 6;
			stopit = 4;
		}
	}
}

static int launch_recovery()
{
	sctrlSESetBootConfFileIndex(BOOT_MODE_RECOVERY);
	return sctrlKernelExitVSH(NULL);
}

int vshmenu_thread(SceSize args, void *argp)
{
	sceKernelChangeThreadPriority(0, 24);

	sctrlSEGetConfig((SEConfig *)&config);
	vctrlVSHRegisterVshMenu(CtrlHooked);

	while(1)
	{
		sceDisplayWaitVblankStart();

		// stop request
		if (stopit == 4)
		{
			stopit = 0;
			int recovery_error = launch_recovery();
			if (recovery_error < 0)
				menu_mode = 1;
		}
		else if (stopit)
			break;

		if (inited == 1)
		{
			menu_setup(&config, videoisos, nvideoisos, &selected);
			inited = 2;
		}
		else if (inited == 2 && menu_mode != 6)
		{
			menu_draw();
			menu_setup(&config, videoisos, nvideoisos, &selected);
		}

		button_func();
	}

	if (configchanged && (stopit == 2 || stopit == 3))
	{
		int result = sctrlSESetConfig((SEConfig *)&config);
		if (result < 0)
		{
			printf("M33: failed to save VSH settings (0x%08X)\n", result);
			stopit = 1;
		}
	}

	if (stopit == 2)
	{
		scePowerRequestStandby();
	}

	if (stopit == 3)
	{
		scePowerRequestColdReset(0);
	}

	int  disctype = 0;
	char *p = NULL;

	if (selected != -1)
	{
		snprintf(buf, sizeof(buf), "ms0:/ISO/VIDEO/%s", videoisos[selected].filename);
		p = buf;
		disctype = videoisos[selected].disctype;
	}

	int result = vctrlVSHExitVSHMenu((SEConfig *)&config, p, disctype);
	if (result < 0)
		printf("M33: failed to save VSH settings (0x%08X)\n", result);
	return sceKernelExitDeleteThread(0);
}

int module_start(SceSize args, void *argp)
{
	if (args != 0)
	{
		char *str = argp;
		int i;

		for (i = strlen(str)-2; i >= 0; i--)
		{
			if (str[i] == '/')
			{
				strcpy(videoiso_sel, str+i+1);
				break;
			}
		}
	}

	thid = sceKernelCreateThread("VshMenu_Thread", vshmenu_thread, 0x10, 0x1000, 0, 0);

	if (thid >= 0)
		sceKernelStartThread(thid, 0, 0);

	return 0;
}

int module_stop(SceSize args, void *argp)
{
	SceUInt timeout = 100000;

	stopit = 1;

	if (sceKernelWaitThreadEnd(thid, &timeout) < 0)
		sceKernelTerminateDeleteThread(thid);

	return 0;
}
