TARGET = recovery
OBJS = main.o menu.o mydebug.o conf.o display.o recovery_usb.o

INCDIR = ../include

CFLAGS = -O2 -Os -G0 -Wall -fno-pic
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
ifdef FW_TT
CFLAGS += -DFW_TT=1
endif

LIBS = -lpspsdk -lansic -lpspsystemctrl_user -lpspusb -lpspreg -lpsppower -lpspdisplay -lpspge -lpspctrl
ifdef FW_TT
LIBS += -lpspkubridge
endif
BUILD_PRX = 1
PRX_EXPORTS = exports.exp
LDFLAGS = -nostartfiles
FW_NUM ?= 500
PSP_FW_VERSION = $(FW_NUM)

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
