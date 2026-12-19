/*****************************************
 * Recovery - menu			 *
 * 			by harleyg :)	 *
 * 	based on menu example by danzel	 *
 *****************************************/
#include <pspctrl.h>
#include "mydebug.h"

#define SELECTBUTTON PSP_CTRL_CROSS
#define CANCELBUTTON PSP_CTRL_TRIANGLE
#define FOOTER_ROW 31
#define STATUS_ROW (FOOTER_ROW + 1)
#define RGB(r, g, b) (0xFF000000 | ((b)<<16) | ((g)<<8) | (r))
#define printf myDebugScreenPrintf
#define setTextColor myDebugScreenSetTextColor
#define setXY myDebugScreenSetXY
#define clearScreen myDebugScreenClear

int doMenu(char* picks[], int count, int selected, char* message, int x, int y) {
	int done = 0;
	int first = 0;
	int visible = FOOTER_ROW - y - 1;
	while (!done) {
		SceCtrlData pad;
		int onepressed = 0;
		int i;
		
		setXY(0, 1);
		setTextColor(RGB(255, 0, 0));
		/*setTextColor(RGB(216, 216, 216));
		printf(" by harleyg\n\n");
		setTextColor(RGB(0, 0, 0));*/
		printf(" %s", message);

		if (selected < first)
			first = selected;
		else if (selected >= first + visible)
			first = selected - visible + 1;

		for(i=0;i<visible && first+i<count;i++) {
			int index = first + i;
			setXY(x, y+i);
			if(picks[index] == 0) break;
			if(selected == index) {
				setTextColor(RGB(255, 0, 0));
				printf(" %-64s\n", picks[index]);
			} else {
				setTextColor(RGB(255, 255, 255));
				printf(" %-64s\n", picks[index]);
			}
		}
		setTextColor(RGB(255, 0, 0));
		setXY(0, FOOTER_ROW);
		printf(" ****************************************************************** \n\n");
			
		while (!onepressed) {
			sceCtrlReadBufferPositive(&pad, 1);
			onepressed = (  (pad.Buttons & SELECTBUTTON ) ||
					(pad.Buttons & CANCELBUTTON ) ||
					(pad.Buttons & PSP_CTRL_UP  ) ||
					(pad.Buttons & PSP_CTRL_DOWN));
		}
		if (pad.Buttons & SELECTBUTTON)	{ done = 1; }
		if (pad.Buttons & PSP_CTRL_UP)	{ selected = (selected + count - 1) % count; }
		if (pad.Buttons & PSP_CTRL_DOWN){ selected = (selected+1) % count; }
		if (pad.Buttons & CANCELBUTTON)	{ done = 1; selected = -1; }
		while (onepressed) {
			sceCtrlReadBufferPositive(&pad, 1); 
			onepressed = (  (pad.Buttons & SELECTBUTTON ) ||
					(pad.Buttons & CANCELBUTTON ) ||
					(pad.Buttons & PSP_CTRL_UP  ) ||
					(pad.Buttons & PSP_CTRL_DOWN));
		}
	}
	setXY(0, STATUS_ROW);
	return selected;
}
