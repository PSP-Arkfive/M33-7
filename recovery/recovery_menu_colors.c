#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <pspctrl.h>
#include "mydebug.h"

int doMenu(char *picks[], int count, int selected, char *message, int x, int y);

static u32 color;
static int samples;
static int heading, normal, selected, status;
static int current_y, last_row, first_row;
static const unsigned int *buttons;

void myDebugScreenSetTextColor(u32 value) { color = value; }
void myDebugScreenSetXY(int x, int y) { (void)x; current_y = y; }
void myDebugScreenPrintf(const char *format, ...)
{
	char text[128];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	if (strcmp(text, " Recovery mode\n") == 0)
		heading = color == 0xFF0000FF;
	else if (strncmp(text, " First ", 7) == 0)
	{
		normal = color == 0xFFFFFFFF;
		first_row = current_y;
	}
	else if (strncmp(text, " Second ", 8) == 0)
		selected = color == 0xFF0000FF;
	else if (strncmp(text, " Last ", 6) == 0 && color == 0xFF0000FF)
		last_row = current_y;
	else if (strstr(text, "----") != NULL)
		status = color == 0xFF0000FF;
}
int sceCtrlReadBufferPositive(SceCtrlData *pad, int count)
{
	assert(count == 1);
	memset(pad, 0, sizeof(*pad));
	pad->Buttons = buttons[samples++];
	return 1;
}

int main(void)
{
	char *items[] = { "First", "Second", NULL };
	char *long_items[] = { "First", "2", "3", "4", "5", "6", "7", "8",
		"9", "10", "11", "12", "13", "14", "15", "Last" };
	static const unsigned int select_buttons[] = { PSP_CTRL_CROSS, 0 };
	static const unsigned int wrap_buttons[] = { PSP_CTRL_UP, 0, PSP_CTRL_CROSS, 0 };
	static const unsigned int return_buttons[] = { PSP_CTRL_DOWN, 0, PSP_CTRL_CROSS, 0 };

	buttons = select_buttons;
	assert(doMenu(items, 2, 1, "Test", 0, 7) == 1);
	assert(heading && normal && selected && status);
	samples = 0;
	buttons = wrap_buttons;
	assert(doMenu(long_items, 16, 0, "Test", 2, 7) == 15);
	assert(last_row == 19);
	samples = 0;
	first_row = -1;
	buttons = return_buttons;
	assert(doMenu(long_items, 16, 15, "Test", 2, 7) == 0);
	assert(first_row == 7);
	return 0;
}
