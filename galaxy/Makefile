TARGET = galaxy
OBJS = main.o csoread.o exports.o

BUILD_PRX=1
PRX_EXPORTS=exports.exp

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS=1
FW_NUM ?= 500
PSP_FW_VERSION = $(FW_NUM)

INCDIR = ../include
CFLAGS = -O2 -G0 -Wall -fno-pic
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
ifdef FW_TT
CFLAGS += -DFW_TT=1
endif

LIBDIR = ../lib
LIBS = -lpspkernel -lpspsystemctrl_kernel

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
