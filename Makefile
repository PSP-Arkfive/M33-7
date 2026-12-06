PY = $(shell which python3)
PSPDEV = $(shell psp-config --pspdev-path)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk
PSPGZ = $(CFWSDK)/build-tools/gz/pspgz.py
KHDR = $(CFWSDK)/build-tools/gz/SystemControl.hdr
UHDR = $(CFWSDK)/build-tools/gz/UserModule.hdr
BUILDTOOLS = $(CFWSDK)/build-tools

FLASH0 ?= ./build/flash0

all: _prep _btcnf _galaxy _idcanager _march33 _popcorn _satelite _systemctrl _vshctrl _recovery _pkg

_pkg:
	$(PY) $(BUILDTOOLS)/pack/pack.py -p dist/FLASH500.M33 flash0.txt -s

_prep:
	mkdir -p dist/flash0/kd/
	mkdir -p dist/flash0/vsh/module
	$(MAKE) -C psp-packer_m33

_btcnf:
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_umd.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_umd.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_umd.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_m33.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_m33.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_m33.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_np.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_np.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_np.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_recovery.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_02g_recovery.txt 0x05000010
	$(PY) $(BUILDTOOLS)/btcnf.py build bootcnf/pspbtcnf_03g_recovery.txt 0x05000010
	cp bootcnf/*.bin dist/flash0/kd/

_galaxy:
	make -C galaxy
	psp-packer_m33/psp-packer galaxy/galaxy.prx dist/flash0/kd/galaxy.prx

_idcanager:
	make -C idcanager
	psp-packer_m33/psp-packer idcanager/idcanager.prx dist/flash0/kd/idcanager.prx

_march33:
	make -C march33
	psp-packer_m33/psp-packer march33/march33.prx dist/flash0/kd/march33.prx

_popcorn:
	make -C popcorn
	psp-packer_m33/psp-packer popcorn/popcorn.prx dist/flash0/kd/popcorn.prx

_satelite:
	make -C satelite
	cp satelite/satelite.prx dist/flash0/vsh/module/satelite.prx

_rebootex:
	make -C rebootex
	cp rebootex/rebootex.h systemctrl/

_systemctrl: _rebootex
	make -C systemctrl
	psp-packer_m33/psp-packer systemctrl/systemctrl.prx dist/flash0/kd/systemctrl.prx

_vshctrl:
	make -C vshctrl
	psp-packer_m33/psp-packer vshctrl/vshctrl.prx dist/flash0/kd/vshctrl.prx

_recovery:
	make -C recovery
	psp-packer_m33/psp-packer recovery/recovery.prx dist/flash0/vsh/module/recovery.prx

clean:
	rm -rf dist
	rm -f bootcnf/*.bin
	rm -f systemctrl/rebootex.h
	make -C psp-packer_m33 clean
	make -C galaxy clean
	make -C idcanager clean
	make -C march33 clean
	make -C popcorn clean
	make -C satelite clean
	make -C systemctrl clean
	make -C vshctrl clean
	make -C recovery clean
	make -C rebootex clean
