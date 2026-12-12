TARGET = recovery
OBJS = main.o menu.o mydebug.o conf.o display.o recovery_usb.o

INCDIR = ../include

CFLAGS = -O2 -Os -G0 -Wall -fno-pic
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
ifdef FW_TT
CFLAGS += -DFW_TT=1
endif

LIBS = -lpspsdk -lansic -lpspusb_driver -lpspreg_driver -lpsppower_driver -lpspdisplay_driver -lpspge_driver -lpspctrl_driver
BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
LDFLAGS = -nostartfiles
FW_NUM ?= 500
PSP_FW_VERSION = $(FW_NUM)

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
