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

void myDebugScreenSetTextColor(u32 value) { color = value; }
void myDebugScreenSetXY(int x, int y) { (void)x; (void)y; }
void myDebugScreenPrintf(const char *format, ...)
{
	char text[128];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	if (strcmp(text, " Recovery mode\n") == 0)
		heading = color == 0xFF0000FF;
	else if (strcmp(text, " First\n") == 0)
		normal = color == 0xFFFFFFFF;
	else if (strcmp(text, " Second\n") == 0)
		selected = color == 0xFF0000FF;
	else if (strstr(text, "----") != NULL)
		status = color == 0xFF0000FF;
}
int sceCtrlReadBufferPositive(SceCtrlData *pad, int count)
{
	assert(count == 1);
	memset(pad, 0, sizeof(*pad));
	if (samples++ == 0)
		pad->Buttons = PSP_CTRL_CROSS;
	return 1;
}

int main(void)
{
	char *items[] = { "First", "Second", NULL };
	assert(doMenu(items, 2, 1, "Test", 0, 7) == 1);
	assert(heading && normal && selected && status);
	return 0;
}
