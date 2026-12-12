/*****************************************
 * Recovery - mydebug                    *
 *                      by harleyg :)    *
 *****************************************/


#include <stdio.h>
#include <psptypes.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <stdarg.h>
#include <pspdebug.h>
#include <pspkdebug.h>
#include <pspkerror.h>
#include <psperror.h>
#include <string.h>

#include "mydebug.h"

#define PSP_SCREEN_WIDTH 480
#define PSP_SCREEN_HEIGHT 272
#define PSP_LINE_SIZE 512
#define PSP_PIXEL_FORMAT 3

static int X = 0, Y = 0;
static int MX=68, MY=34;
static u32 bg_col = 0xFF000000, fg_col = 0xFF0000FF;
static u32* g_vram_base = (u32 *) 0x04000000;
static int g_vram_offset = 0;

static int init = 0;
static SceUID overlay_memory = -1;
static SceUID overlay_thread = -1;

static void clear_screen(u32 color)
{
    int x;
    u32 *vram = g_vram_base + (g_vram_offset>>2);

    for(x = 0; x < (PSP_LINE_SIZE * PSP_SCREEN_HEIGHT); x++)
    {
                *vram++ = color; 
    }
}

void myDebugScreenInit()
{
   if (overlay_memory >= 0)
      return;
   X = Y = 0;
   /* Place vram in uncached memory */
   g_vram_base = (void *) (0x40000000 | (u32) sceGeEdramGetAddr());
   g_vram_offset = 0;
   sceDisplaySetMode(0, PSP_SCREEN_WIDTH, PSP_SCREEN_HEIGHT);
   sceDisplaySetFrameBuf((void *) g_vram_base, PSP_LINE_SIZE, PSP_PIXEL_FORMAT, 1);
   clear_screen(bg_col);
   init = 1;
}

static int overlay_framebuffer(u32 **framebuffer, int *stride)
{
   int mode, width, height, format, result;
   void *address = NULL;

   result = sceDisplayGetMode(&mode, &width, &height);
   if (result < 0)
      return result;
   if (width != PSP_SCREEN_WIDTH || height != PSP_SCREEN_HEIGHT)
      return (int)SCE_ERROR_ERRNO_EINVAL;
   result = sceDisplayGetFrameBuf(&address, stride, &format, PSP_DISPLAY_SETBUF_IMMEDIATE);
   if (result < 0)
      return result;
   if (!address || *stride < PSP_SCREEN_WIDTH || format != PSP_PIXEL_FORMAT)
      return (int)SCE_ERROR_ERRNO_EINVAL;
   *framebuffer = (u32 *)((u32)address | 0x40000000);
   return 0;
}

static int overlay_renderer(SceSize args, void *argp)
{
   int last_error = 0;
   (void)args;
   (void)argp;

   while (1)
   {
      u32 *framebuffer;
      int stride, y;
      int result = sceDisplayWaitVblankStart();
      if (result >= 0)
         result = overlay_framebuffer(&framebuffer, &stride);
      if (result < 0)
      {
         if (result != last_error)
            sceKernelPrintf("Recovery overlay error: 0x%08X\n", (unsigned int)result);
         last_error = result;
         sceKernelDelayThread(16667);
         continue;
      }
      last_error = 0;
      for (y = 0; y < PSP_SCREEN_HEIGHT; y++)
         memcpy(framebuffer + y * stride, g_vram_base + y * PSP_LINE_SIZE, PSP_SCREEN_WIDTH * sizeof(u32));
   }
   return 0;
}

int myDebugScreenStartOverlay(void)
{
   u32 *framebuffer;
   int stride, result;

   result = overlay_framebuffer(&framebuffer, &stride);
   if (result < 0)
      return result;
   overlay_memory = sceKernelAllocPartitionMemory(PSP_MEMORY_PARTITION_KERNEL, "RecoveryScreen", PSP_SMEM_Low,
                                                 PSP_LINE_SIZE * PSP_SCREEN_HEIGHT * sizeof(u32), NULL);
   if (overlay_memory < 0)
      return overlay_memory;
   g_vram_base = sceKernelGetBlockHeadAddr(overlay_memory);
   if (!g_vram_base)
   {
      myDebugScreenStopOverlay();
      return (int)SCE_KERNEL_ERROR_NO_MEMORY;
   }
   X = Y = 0;
   g_vram_offset = 0;
   clear_screen(bg_col);
   init = 1;
   overlay_thread = sceKernelCreateThread("RecoveryDisplay", overlay_renderer, 0x10, 0x1000, 0, NULL);
   if (overlay_thread < 0)
   {
      result = overlay_thread;
      myDebugScreenStopOverlay();
      return result;
   }
   result = sceKernelStartThread(overlay_thread, 0, NULL);
   if (result < 0)
   {
      int cleanup = sceKernelDeleteThread(overlay_thread);
      if (cleanup < 0)
         sceKernelPrintf("Recovery display thread cleanup failed: 0x%08X\n", (unsigned int)cleanup);
      overlay_thread = -1;
      myDebugScreenStopOverlay();
      return result;
   }
   return 0;
}

int myDebugScreenStopOverlay(void)
{
   int result;
   if (overlay_thread >= 0)
   {
      result = sceKernelTerminateDeleteThread(overlay_thread);
      if (result < 0)
      {
         sceKernelPrintf("Recovery display thread cleanup failed: 0x%08X\n", (unsigned int)result);
         return result;
      }
      overlay_thread = -1;
   }
   if (overlay_memory >= 0)
   {
      result = sceKernelFreePartitionMemory(overlay_memory);
      if (result < 0)
      {
         sceKernelPrintf("Recovery display memory cleanup failed: 0x%08X\n", (unsigned int)result);
         return result;
      }
      overlay_memory = -1;
   }
   init = 0;
   return 0;
}

void myDebugScreenSetBackColor(u32 colour)
{
   bg_col = colour;
}

void myDebugScreenSetTextColor(u32 colour)
{
   fg_col = colour;
}

extern u8 msx[];


void
myDebugScreenPutChar( int x, int y, u32 color, u8 ch)
{
   int 	i,j, l;
   u8	*font;
   u32  pixel;
   u32 *vram_ptr;
   u32 *vram;

   if(!init)
   {
           return;
   }

   vram = g_vram_base + (g_vram_offset>>2) + x;
   vram += (y * PSP_LINE_SIZE);
   
   font = &msx[ (int)ch * 8];
   for (i=l=0; i < 8; i++, l+= 8, font++)
   {
      vram_ptr  = vram;
      for (j=0; j < 8; j++)
        {
          if ((*font & (128 >> j)))
              pixel = color;
          else
              pixel = bg_col;

          *vram_ptr++ = pixel; 
        }
      vram += PSP_LINE_SIZE;
   }
}

static void  clear_line( int Y)
{
   int i;
   for (i=0; i < MX; i++)
    myDebugScreenPutChar( i*7 , Y * 8, bg_col, 219);
}

/* Print non-nul terminated strings */
int myDebugScreenPrintData(const char *buff, int size)
{
        int i;
        int j;
        char c;

        for (i = 0; i < size; i++)
        {
                c = buff[i];
                switch (c)
                {
                        case '\n':
                                                X = 0;
                                                Y ++;
                                                if (Y == MY)
                                                        Y = 0;
                                                clear_line(Y);
                                                break;
                        case '\t':
                                                for (j = 0; j < 5; j++) {
                                                        myDebugScreenPutChar( X*7 , Y * 8, fg_col, ' ');
                                                        X++;
                                                }
                                                break;
                        default:
                                                myDebugScreenPutChar( X*7 , Y * 8, fg_col, c);
                                                X++;
                                                if (X == MX)
                                                {
                                                        X = 0;
                                                        Y++;
                                                        if (Y == MY)
                                                                Y = 0;
                                                        clear_line(Y);
                                                }
                }
        }

        return i;
}

void myDebugScreenPrintf(const char *format, ...)
{
   va_list	opt;
   char     buff[2048];
   int		bufsz;
   
   if(!init)
   {
           return;
   }
   
   va_start(opt, format);
   bufsz = vsnprintf( buff, (size_t) sizeof(buff), format, opt);
   (void) myDebugScreenPrintData(buff, bufsz);
}


void myDebugScreenSetXY(int x, int y)
{
        if( x<MX && x>=0 ) X=x;
        if( y<MY && y>=0 ) Y=y;
}

void myDebugScreenSetOffset(int offset)
{
        g_vram_offset = offset;
}

int myDebugScreenGetX()
{
        return X;
}

int myDebugScreenGetY()
{
        return Y;
}

void myDebugScreenClear()
{
        int y;

        if(!init)
        {
                return;
        }

        for(y=0;y<MY;y++)
                clear_line(y);
        myDebugScreenSetXY(0,0);
        clear_screen(bg_col);
}
