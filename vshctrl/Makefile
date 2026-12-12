TARGET = vshctrl
OBJS = main.o iopatches.o virtualpbpmgr.o exports.o

INCDIR = ../include
CFLAGS = -O2 -Os -G0 -Wall -fshort-wchar -fno-pic -mno-check-zero-division
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
ifdef FW_TT
CFLAGS += -DFW_TT=1
endif

BUILD_PRX = 1
PRX_EXPORTS = exports.exp

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
FW_NUM ?= 500
PSP_FW_VERSION = $(FW_NUM)

LIBDIR = ../lib
LIBS = -lpspsystemctrl_kernel -lpsprtc_driver -lpspusb_driver -lpspusbdevice_driver -lpsppower_driver -lpspkernel

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
