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
	$(PY) $(PSPGZ) dist/flash0/kd/galaxy.prx $(KHDR) galaxy/galaxy.prx M33GalaxyController 0x1007

_idcanager:
	make -C idcanager
	$(PY) $(PSPGZ) dist/flash0/kd/idcanager.prx $(KHDR) idcanager/idcanager.prx M33IdCanager_Driver 0x1007

_march33:
	make -C march33
	$(PY) $(PSPGZ) dist/flash0/kd/march33.prx $(KHDR) march33/march33.prx pspMarch33_Driver 0x1007

_popcorn:
	make -C popcorn
	$(PY) $(PSPGZ) dist/flash0/kd/popcorn.prx $(KHDR) popcorn/popcorn.prx M33PopcornManager 0x1007

_satelite:
	make -C satelite
	$(PY) $(PSPGZ) dist/flash0/vsh/module/satelite.prx $(UHDR) satelite/satelite.prx VshCtrlSatelite 0x0000

_rebootex:
	make -C rebootex
	cp rebootex/rebootex.h systemctrl/

_systemctrl: _rebootex
	make -C systemctrl
	$(PY) $(PSPGZ) dist/flash0/kd/systemctrl.prx $(KHDR) systemctrl/systemctrl.prx SystemControl 0x1007

_vshctrl:
	make -C vshctrl
	$(PY) $(PSPGZ) dist/flash0/kd/vshctrl.prx $(KHDR) vshctrl/vshctrl.prx VshControl 0x1007

_recovery:
	make -C recovery
	$(PY) $(PSPGZ) dist/flash0/vsh/module/recovery.prx $(KHDR) recovery/recovery.prx M33Recovery 0x1000

clean:
	rm -rf dist
	rm -f bootcnf/*.bin
	rm -f systemctrl/rebootex.h
	make -C galaxy clean
	make -C idcanager clean
	make -C march33 clean
	make -C popcorn clean
	make -C satelite clean
	make -C systemctrl clean
	make -C vshctrl clean
	make -C recovery clean
	make -C rebootex clean
