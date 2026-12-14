# The SID bridge (README.md): a second Pico 2 W with a SIDKick pico, in place of the SID board.
#   make build    build/sid_bridge.uf2 (the controller's env.sh: Pico SDK from the external drive)
#   make flash    build and load; a running bridge is rebooted into BOOTSEL itself.
#                 With the controller on USB too: SER=<the bridge's serial> (picotool info -a)
#   make monitor  its log (PORT=/dev/cu.usbmodem... if more than one Pico is connected)
ENV = . ../controller/env.sh
SER ?=

build:
	$(ENV) && { [ -f build/build.ninja ] || cmake -B build; } && ninja -C build

flash: build
	$(ENV) && picotool load -x build/sid_bridge.uf2 -f $(if $(SER),--ser $(SER))

PORT ?=
monitor:
	python3 ../controller/tools/monitor.py $(PORT)

clean:
	rm -rf build

.PHONY: build flash monitor clean
