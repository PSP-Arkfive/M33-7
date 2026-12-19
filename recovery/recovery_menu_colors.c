#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <pspctrl.h>
#include "mydebug.h"

int doMenu(char *picks[], int count, int selected, char *message, int x, int y);
int doMenuWithGap(char *picks[], int count, int selected, char *message,
                  int x, int y, int gap_after);

static u32 color;
static int current_x, current_y, frame, samples, input_count, mock_error;
static int rows[2][27], headings, footers;
static u32 colors[2][27];
static const unsigned int *buttons;

void myDebugScreenSetTextColor(u32 value) { color = value; }
void myDebugScreenSetXY(int x, int y) { current_x = x; current_y = y; }

void myDebugScreenPrintf(const char *format, ...)
{
	va_list args;
	const char *text;
	int item = -1;

	va_start(args, format);
	if (strcmp(format, " %s") == 0)
	{
		text = va_arg(args, const char *);
		frame++;
		if (strcmp(text, "Test") == 0 && current_y == 1 && color == 0xFF0000FF)
			headings++;
	}
	else if (strcmp(format, " %-64s\n") == 0)
	{
		text = va_arg(args, const char *);
		if (strcmp(text, "Back") == 0)
		{
			item = 0;
		}
		if (((item == 0 && strcmp(text, "Back") == 0) ||
		     sscanf(text, "Item%d", &item) == 1) &&
		    frame >= 0 && frame < 2 && item >= 0 && item < 27)
		{
			rows[frame][item] = current_y;
			colors[frame][item] = color;
		}
	}
	else if (strchr(format, '*') && current_y == 31 && color == 0xFF0000FF)
	{
		footers++;
	}
	va_end(args);
}

int sceCtrlReadBufferPositive(SceCtrlData *pad, int count)
{
	memset(pad, 0, sizeof(*pad));
	if (count != 1 || samples >= input_count)
	{
		mock_error = 1;
		pad->Buttons = samples++ % 2 ? 0 : PSP_CTRL_CROSS;
		return -1;
	}
	pad->Buttons = buttons[samples++];
	return 1;
}

static void reset_test(const unsigned int *input, int count)
{
	memset(rows, 0xff, sizeof(rows));
	memset(colors, 0, sizeof(colors));
	frame = -1;
	samples = headings = footers = mock_error = 0;
	buttons = input;
	input_count = count;
}

int main(void)
{
	char names[27][8];
	char *items[27];
	static const unsigned int wrap[] = { PSP_CTRL_UP, 0, PSP_CTRL_CROSS, 0 };
	static const unsigned int cancel[] = { PSP_CTRL_TRIANGLE, 0 };
	int i, result;

	for (i = 0; i < 27; i++)
	{
		snprintf(names[i], sizeof(names[i]), "Item%d", i);
		items[i] = names[i];
	}

	reset_test(wrap, sizeof(wrap) / sizeof(wrap[0]));
	result = doMenu(items, 16, 0, "Test", 2, 7);
	if (result != 15 || frame != 1 || headings != 2 || footers != 2 ||
	    current_x != 0 || current_y != 32 || mock_error)
	{
		fprintf(stderr, "Configuration menu navigation failed\n");
		return 1;
	}
	for (i = 0; i < 16; i++)
	{
		if (rows[0][i] != i + 7 || rows[1][i] != i + 7 ||
		    colors[1][i] != (i == 15 ? 0xFF0000FF : 0xFFFFFFFF))
		{
			fprintf(stderr, "Configuration item %d did not remain visible\n", i);
			return 1;
		}
	}

	reset_test(wrap, sizeof(wrap) / sizeof(wrap[0]));
	result = doMenu(items, 27, 0, "Test", 2, 7);
	if (result != 26 || frame != 1 || rows[0][0] != 7 || rows[0][22] != 29 ||
	    rows[0][23] != -1 || rows[1][3] != -1 || rows[1][4] != 7 ||
	    rows[1][26] != 29 || headings != 2 || footers != 2 ||
	    current_x != 0 || current_y != 32 || mock_error)
	{
		fprintf(stderr, "Long menu scrolling failed\n");
		return 1;
	}

	reset_test(cancel, sizeof(cancel) / sizeof(cancel[0]));
	result = doMenu(items, 8, 0, "Test", 2, 7);
	if (result != -1 || current_x != 0 || current_y != 32 || mock_error)
	{
		fprintf(stderr, "Cancel message placement failed\n");
		return 1;
	}

	reset_test(cancel, sizeof(cancel) / sizeof(cancel[0]));
	items[0] = (char *)"Back";
	result = doMenu(items, 8, 0, "Test", 2, 7);
	if (result != -1 || rows[0][0] != 7 || rows[0][1] != 9 ||
	    rows[0][7] != 15 || current_x != 0 || current_y != 32 || mock_error)
	{
		fprintf(stderr, "Plugin gap placement failed\n");
		return 1;
	}
	return 0;
}
