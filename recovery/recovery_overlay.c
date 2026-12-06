#include <assert.h>
#include <stdarg.h>

#include <pspkernel.h>
#include <pspdisplay.h>
#include "mydebug.h"

u8 msx[256 * 8];
static u32 screen[512 * 272];
static int format = PSP_DISPLAY_PIXEL_FORMAT_8888;
static int width = 480;
static int alloc_result = 1;
static int create_result = 2;
static int start_result;
static int frees, deletes, terminates;

int sceDisplayGetMode(int *mode, int *w, int *h)
{
	*mode = 0; *w = width; *h = 272;
	return 0;
}
int sceDisplayGetFrameBuf(void **address, int *stride, int *pixel, int sync)
{
	(void)sync;
	*address = screen; *stride = 512; *pixel = format;
	return 0;
}
int sceDisplaySetMode(int mode, int w, int h) { (void)mode; (void)w; (void)h; assert(0); return 0; }
int sceDisplaySetFrameBuf(void *top, int stride, int pixel, int sync)
{ (void)top; (void)stride; (void)pixel; (void)sync; assert(0); return 0; }
int sceDisplayWaitVblankStart(void) { return 0; }
void *sceGeEdramGetAddr(void) { assert(0); return NULL; }
void Kprintf(const char *fmt, ...) { (void)fmt; }
SceUID sceKernelAllocPartitionMemory(SceUID part, const char *name, int type, SceSize size, void *addr)
{ (void)part; (void)name; (void)type; (void)addr; assert(size == sizeof(screen)); return alloc_result; }
void *sceKernelGetBlockHeadAddr(SceUID id) { assert(id == 1); return screen; }
int sceKernelFreePartitionMemory(SceUID id) { assert(id == 1); frees++; return 0; }
SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int priority,
                            int stack, SceUInt attr, SceKernelThreadOptParam *opt)
{ (void)name; (void)entry; (void)priority; (void)stack; (void)attr; (void)opt; return create_result; }
int sceKernelStartThread(SceUID id, SceSize size, void *arg)
{ assert(id == 2 && size == 0 && !arg); return start_result; }
int sceKernelDeleteThread(SceUID id) { assert(id == 2); deletes++; return 0; }
int sceKernelTerminateDeleteThread(SceUID id) { assert(id == 2); terminates++; return 0; }
int sceKernelDelayThread(SceUInt delay) { (void)delay; return 0; }

int main(void)
{
	width = 720;
	assert(myDebugScreenStartOverlay() < 0 && frees == 0);
	width = 480;
	format = 0;
	assert(myDebugScreenStartOverlay() < 0 && frees == 0);
	format = PSP_DISPLAY_PIXEL_FORMAT_8888;
	alloc_result = -10;
	assert(myDebugScreenStartOverlay() == -10 && frees == 0);
	alloc_result = 1;
	create_result = -11;
	assert(myDebugScreenStartOverlay() == -11 && frees == 1);
	create_result = 2;
	start_result = -12;
	assert(myDebugScreenStartOverlay() == -12 && frees == 2 && deletes == 1);
	start_result = 0;
	assert(myDebugScreenStartOverlay() == 0);
	myDebugScreenInit();
	myDebugScreenStopOverlay();
	assert(frees == 3 && terminates == 1);
	return 0;
}
