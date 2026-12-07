# SID player: build, flash and test.
#   make            both firmware images
#   make flash-dk   build and flash the nRF52840 DK
#   make test       the C64 emulator's host tests (../common/c64)
#   make clean

WEST = . ./env.sh && west

.PHONY: all dk nano flash-dk test test-cpu test-sid test-rsid clean

all: dk nano

dk:
	$(WEST) build -b nrf52840dk/nrf52840 -d build-dk --no-sysbuild

nano:
	$(WEST) build -b promicro_nrf52840/nrf52840/uf2 -d build-nano --no-sysbuild
	@echo "UF2: build-nano/zephyr/zephyr.uf2 (double-tap reset, copy onto NICENANO)"

flash-dk: dk
	$(WEST) flash -d build-dk

# The emulator's host tests live with it, in ../common/c64
test test-cpu test-sid test-rsid:
	$(MAKE) -C ../common/c64 $@

clean:
	rm -rf build-dk build-nano
