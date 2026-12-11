PY = $(shell which python3)
PSPDEV = $(shell psp-config --pspdev-path)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk
PSPGZ = $(CFWSDK)/build-tools/gz/pspgz.py
KHDR = $(CFWSDK)/build-tools/gz/SystemControl.hdr
UHDR = $(CFWSDK)/build-tools/gz/UserModule.hdr
BUILDTOOLS = $(CFWSDK)/build-tools

FLASH0 ?= ./build/flash0

# Target firmware: make FW=500 or make FW=550
FW ?= 500
ifeq ($(FW),500)
BTCNF_VER = 0x05000010
else ifeq ($(FW),550)
BTCNF_VER = 0x05050010
else
$(error Unsupported FW=$(FW), use FW=500 or FW=550)
endif
export FW

all: _prep _btcnf _galaxy _idcanager _march33 _popcorn _satelite _systemctrl _vshctrl _recovery _pkg

_pkg:
	$(PY) $(BUILDTOOLS)/pack/pack.py -p dist/FLASH$(FW).M33 flash0.txt -s

_prep:
	mkdir -p dist/flash0/kd/
	mkdir -p dist/flash0/vsh/module
	$(MAKE) -C psp-packer

_btcnf:
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_umd.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_umd.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_umd.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_m33.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_m33.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_m33.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_np.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_np.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_np.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_recovery.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_recovery.txt $(BTCNF_VER)
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_recovery.txt $(BTCNF_VER)
	cp bootcnf/*.bin dist/flash0/kd/

_galaxy:
	make -C galaxy
	psp-packer/psp-packer -i galaxy/galaxy.prx -o dist/flash0/kd/galaxy.prx -d $(FW)

_idcanager:
	make -C idcanager
	psp-packer/psp-packer -i idcanager/idcanager.prx -o dist/flash0/kd/idcanager.prx -d $(FW)

_march33:
	make -C march33
	psp-packer/psp-packer -i march33/march33.prx -o dist/flash0/kd/march33.prx -d $(FW)

_popcorn:
	make -C popcorn
	psp-packer/psp-packer -i popcorn/popcorn.prx -o dist/flash0/kd/popcorn.prx -d $(FW)

_satelite:
	make -C satelite
	cp satelite/satelite.prx dist/flash0/vsh/module/satelite.prx

_rebootex:
	make -C rebootex
	cp rebootex/rebootex.h systemctrl/

_systemctrl: _rebootex
	make -C systemctrl
	psp-packer/psp-packer -i systemctrl/systemctrl.prx -o dist/flash0/kd/systemctrl.prx -d $(FW)

_vshctrl:
	make -C vshctrl
	psp-packer/psp-packer -i vshctrl/vshctrl.prx -o dist/flash0/kd/vshctrl.prx -d $(FW)

_recovery:
	make -C recovery
	cp recovery/recovery.prx dist/flash0/vsh/module/recovery.prx
#	psp-packer/psp-packer -i recovery/recovery.prx -o dist/flash0/vsh/module/recovery.prx -d $(FW)

clean:
	rm -rf dist
	rm -f bootcnf/*.bin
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
