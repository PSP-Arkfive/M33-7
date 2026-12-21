PY = $(shell which python3)
PSPDEV = $(shell psp-config --pspdev-path)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk
PSPGZ = $(CFWSDK)/build-tools/gz/pspgz.py
KHDR = $(CFWSDK)/build-tools/gz/SystemControl.hdr
UHDR = $(CFWSDK)/build-tools/gz/UserModule.hdr
BUILDTOOLS = $(CFWSDK)/build-tools

FLASH0 ?= ./build/flash0

# Target firmware: make FW=401, FW=401TT, FW=420, FW=421, FW=500, FW=550, FW=570 or FW=502TT, FW=555TT
FW ?= 500
# Boot configs, flash0 package list and package name suffix, Testing Tool firmwares are 01g only
BOOTCNF = bootcnf
BOOTCNF_FILES = $(filter-out %_04g_m33.txt %_04g_np.txt %_04g_recovery.txt %_04g_umd.txt %_05g_m33.txt %_05g_np.txt %_05g_recovery.txt %_05g_umd.txt,$(wildcard $(BOOTCNF)/*.txt))
FLASH0_LIST = flash0.txt
PKG_NAME = $(FW)
# Numeric firmware version and Testing Tool flag passed to the sub-makefiles
FW_NUM = $(patsubst %TT,%,$(FW))
ifneq ($(FW),$(FW_NUM))
export FW_TT = 1
endif
ifeq ($(FW),401)
BTCNF_VER = 0x04000110
NIDMAP_FW = 401
BOOTCNF = bootcnf_401
FLASH0_LIST = flash0_401.txt
else ifeq ($(FW),401TT)
BTCNF_VER = 0x04000110
NIDMAP_FW = 401
BOOTCNF = bootcnf_401tt
FLASH0_LIST = flash0_tt.txt
PKG_NAME = 401TT
else ifeq ($(FW),420)
BTCNF_VER = 0x04020010
NIDMAP_FW = 420
BOOTCNF = bootcnf_420
FLASH0_LIST = flash0_420.txt
else ifeq ($(FW),421)
BTCNF_VER = 0x04020110
NIDMAP_FW = 420
BOOTCNF = bootcnf_420
FLASH0_LIST = flash0_420.txt
else ifeq ($(FW),500)
BTCNF_VER = 0x05000010
NIDMAP_FW = 500
else ifeq ($(FW),550)
BTCNF_VER = 0x05050010
NIDMAP_FW = 550
else ifeq ($(FW),570)
BTCNF_VER = 0x05070010
NIDMAP_FW = 570
BOOTCNF_FILES = $(wildcard $(BOOTCNF)/*_04g_*.txt $(BOOTCNF)/*_05g_*.txt)
FLASH0_LIST = flash0_570.txt
else ifeq ($(FW),502TT)
BTCNF_VER = 0x05000210
NIDMAP_FW = 500
BOOTCNF = bootcnf_tt
FLASH0_LIST = flash0_tt.txt
PKG_NAME = 502TT
else ifeq ($(FW),555TT)
BTCNF_VER = 0x05050510
NIDMAP_FW = 550
BOOTCNF = bootcnf_tt
FLASH0_LIST = flash0_tt.txt
PKG_NAME = 555TT
else
$(error Unsupported FW=$(FW), use FW=401, 401TT, 420, 421, 500, 550, 570, 502TT or 555TT)
endif
BASE_FLASH0_LIST := $(FLASH0_LIST)
ifneq ($(filter 401 420 421,$(FW)),)
ifneq ($(strip $(USBDEVICE_PRX)),)
FLASH0_LIST = dist/flash0_$(FW)_with_usb.txt
endif
endif
export FW FW_NUM NIDMAP_FW

all: _prep _btcnf _galaxy _idcanager _march33 _popcorn _satelite _systemctrl _vshctrl _recovery _pkg

ifneq ($(filter 401 420 421,$(FW)),)
ifneq ($(strip $(USBDEVICE_PRX)),)
_pkg: _usbdevice_4xx
_usbdevice_4xx: $(USBDEVICE_PRX)
	mkdir -p dist/flash0/kd
	cp "$<" dist/flash0/kd/usbdevice.prx
	cp $(BASE_FLASH0_LIST) $(FLASH0_LIST)
	printf '%s\n' '/kd/usbdevice.prx,dist/flash0/kd/usbdevice.prx' >> $(FLASH0_LIST)
endif
endif

_pkg:
	$(PY) $(BUILDTOOLS)/pack/pack.py -p dist/FLASH$(PKG_NAME).M33 $(FLASH0_LIST) -s

_prep:
	mkdir -p dist/flash0/kd/
	mkdir -p dist/flash0/vsh/module
	$(MAKE) -C psp-packer

_btcnf:
	for f in $(BOOTCNF_FILES); do $(PY) $(BUILDTOOLS)/btcnf.py build $$f $(BTCNF_VER) || exit 1; done
	for f in $(BOOTCNF_FILES); do cp $${f%.txt}.bin dist/flash0/kd/ || exit 1; done

_galaxy:
	make -C galaxy
	psp-packer/psp-packer -i galaxy/galaxy.prx -o dist/flash0/kd/galaxy.prx -d $(FW_NUM)

_idcanager:
	make -C idcanager
	psp-packer/psp-packer -i idcanager/idcanager.prx -o dist/flash0/kd/idcanager.prx -d $(FW_NUM)

_march33:
	make -C march33
	psp-packer/psp-packer -i march33/march33.prx -o dist/flash0/kd/march33.prx -d $(FW_NUM)

_popcorn:
	make -C popcorn
	psp-packer/psp-packer -i popcorn/popcorn.prx -o dist/flash0/kd/popcorn.prx -d $(FW_NUM)

_satelite:
	make -C satelite
	cp satelite/satelite.prx dist/flash0/vsh/module/satelite.prx

_rebootex:
	make -C rebootex
	cp rebootex/rebootex.h systemctrl/

_systemctrl: _rebootex
	make -C systemctrl
	psp-packer/psp-packer -i systemctrl/systemctrl.prx -o dist/flash0/kd/systemctrl.prx -d $(FW_NUM)

_vshctrl:
	make -C vshctrl
	psp-packer/psp-packer -i vshctrl/vshctrl.prx -o dist/flash0/kd/vshctrl.prx -d $(FW_NUM)

_recovery:
	make -C recovery
	cp recovery/recovery.prx dist/flash0/vsh/module/recovery.prx
	psp-packer/psp-packer -i recovery/recovery.prx -o dist/flash0/vsh/module/recovery.prx -d $(FW_NUM)

clean:
	rm -rf dist
	rm -f bootcnf/*.bin
	rm -f bootcnf_401/*.bin
	rm -f bootcnf_401tt/*.bin
	rm -f bootcnf_420/*.bin
	rm -f systemctrl/rebootex.h
	make -C psp-packer clean
	make -C galaxy clean
	make -C idcanager clean
	make -C march33 clean
	make -C popcorn clean
	make -C satelite clean
	make -C systemctrl clean
	make -C vshctrl clean
	make -C recovery clean
	make -C rebootex clean
