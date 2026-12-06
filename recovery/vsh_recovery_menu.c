#include <assert.h>
#include <string.h>

#include <pspctrl.h>
#include <systemctrl_se.h>

#include "../satelite/videoiso.h"

int menu_setup(SEConfigM33 *conf, VideoIso *isos, int nisos, int *sel);
int menu_ctrl(u32 buttons, u32 button_on);
int menu_draw(void);
extern int configchanged;

int pwidth = 480;
char buf[192];
static int saw_launch;
static int saw_settings;
static int background;
static int launch_background;
static int launch_x;
static int shutdown_x;
static size_t launch_width;
static size_t shutdown_width;

int blit_setup(void) { return 0; }
void blit_set_color(int fg, int bg) { (void)fg; background = bg; }
int blit_string(int x, int y, const char *text)
{
	int scale = pwidth == 720 ? 2 : 1;
	assert(x >= 0 && (x + (int)strlen(text) * 8) * scale <= pwidth);
	assert(y >= 0);
	if (strcmp(text, "LAUNCH RECOVERY") == 0)
	{
		launch_x = x;
		launch_width = strlen(text);
		launch_background = background;
		saw_launch = 1;
	}
	if (strcmp(text, "SHUTDOWN DEVICE") == 0)
	{
		shutdown_x = x;
		shutdown_width = strlen(text);
	}
	if (strcmp(text, "RECOVERY SETTINGS") == 0)
		saw_settings = 1;
	return 0;
}

static int press(u32 button)
{
	return menu_ctrl(button, button);
}

int main(void)
{
	SEConfigM33 config = { 0 };
	int selected = -1;
	int i;

	config.usbcharge = 1;
	assert(menu_setup(&config, NULL, 0, &selected) == 0);
	assert(menu_draw() == 0 && saw_launch && !saw_settings);
	assert(launch_background == (int)0xc00000ff);
	assert(launch_x == shutdown_x && launch_width == shutdown_width);
	pwidth = 720;
	assert(menu_draw() == 0);
	assert(launch_x == shutdown_x && launch_width == shutdown_width);
	for (i = 0; i < 5; i++)
		assert(press(PSP_CTRL_DOWN) == 1);
	assert(menu_draw() == 0 && launch_background == 0xff8080);
	pwidth = 480;
	assert(menu_draw() == 0 && launch_background == 0xff8080);
	assert(press(PSP_CTRL_LEFT) == 1 && !configchanged);
	assert(press(PSP_CTRL_RIGHT) == 1 && !configchanged);
	assert(press(PSP_CTRL_CROSS) == -3 && !configchanged);
	assert(config.usbcharge == 1);
	assert(press(PSP_CTRL_DOWN) == 1);
	assert(press(PSP_CTRL_CROSS) == -1);
	assert(press(PSP_CTRL_DOWN) == 1);
	assert(press(PSP_CTRL_CROSS) == -2);
	assert(press(PSP_CTRL_SELECT) == 0);
	return 0;
}
