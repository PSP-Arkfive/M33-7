TARGET = systemctrl
OBJS = main.o nidresolver.o sysmodpatches.o ms_speed.o isofs_driver.o umd9660_driver.o isoread.o csoread.o malloc.o conf.o kubridge.o systemctrl.o init_patch.o

INCDIR = ../include
CFLAGS = -Os -G0 -Wall -fshort-wchar -fno-pic -mno-check-zero-division
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
ifdef FW_TT
CFLAGS += -DFW_TT=1
endif

BUILD_PRX = 1
PRX_EXPORTS = exports.exp

USE_KERNEL_LIBC=1
USE_KERNEL_LIBS=1
FW_NUM ?= 500
PSP_FW_VERSION = $(FW_NUM)
NIDMAP_FW ?= $(FW_NUM)

LIBDIR = ../lib
LDFLAGS = -nostartfiles -nodefaultlibs
NO_FIXUP_IMPORTS=1

all: postbuild

postbuild: $(TARGET).prx
	$(FIXUP) -m nidmap$(NIDMAP_FW).txt $(TARGET).prx

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
