# The SID bridge (README.md): a second Pico 2 W with a SIDKick pico, in place of the SID board.
#   make build    build/sid_bridge.uf2 (the controller's env.sh: Pico SDK from the external drive)
#   make flash    build and load; a running bridge is rebooted into BOOTSEL itself.
#                 With the controller on USB too: SER=<the bridge's serial> (picotool info -a)
#   make monitor  its log (PORT=/dev/cu.usbmodem... if more than one Pico is connected)
#   make check    host test of the VICE link (src/vice_link.c)
#   make vice     VICE from the submodule (../../vice) with its SID bridge engine, in build-vice/
#   make vice-run ARGS="game.d64"   and start it, with the bridge as its SID
#   make vice-scope ARGS="game.d64"   the same with its picture on the clock (scene VIDEO); the SID on
#                 the bridge if it is plugged in, otherwise the sound here
#   make vice-game ARGS="giana.d64"   games it knows as shapes, like a vector arcade game (title screens as pictures)
#   make midi FILE="song.mid"       play a MIDI file on the bridge over Bluetooth (macOS)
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

check:
	mkdir -p build-host
	cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g -Isrc test/vice_link_test.c src/vice_link.c -o build-host/vice_link_test
	build-host/vice_link_test

FILE ?=
midi: build-host/midi_play
	build-host/midi_play "$(FILE)"

MIDI = ../common/midi
build-host/midi_play: tools/midi_play.m tools/midi_play.plist $(MIDI)/smf.c $(MIDI)/smf.h
	mkdir -p build-host
	clang -fobjc-arc -O2 -Wall -I$(MIDI) tools/midi_play.m $(MIDI)/smf.c -framework Foundation -framework CoreBluetooth \
		-Wl,-sectcreate,__TEXT,__info_plist,tools/midi_play.plist -o $@

# A pseudo-terminal in place of the bridge, to try VICE without hardware (test/fake_bridge.c)
fake:
	mkdir -p build-host
	cc -std=c11 -Wall -Wextra -g -Isrc test/fake_bridge.c src/vice_link.c -o build-host/fake_bridge
	build-host/fake_bridge build-host/writes.txt

# From a copy of the submodule: autogen.sh and configure leave files all over the source tree.
# Needs from Homebrew: autoconf automake pkgconf xa dos2unix sdl2 sdl2_image libusb
VICE_UI ?= --enable-sdl2ui
vice:
	@[ -f ../../vice/vice/configure.ac ] || { echo "VICE is missing: git submodule update --init vice"; exit 1; }
	mkdir -p build-vice
	rsync -a ../../vice/vice/ build-vice/
	cd build-vice && { [ configure -nt configure.ac ] || ./autogen.sh; }
	cd build-vice && { [ config.status -nt configure ] || ./configure $(VICE_UI) --disable-pdf-docs --disable-html-docs; }
	$(MAKE) -C build-vice -j8

ARGS ?=
# With the picture on the clock: the bridge as SID if it is plugged in, otherwise the Mac's sound
BRIDGE = $(shell { ioreg -p IOUSB -w0 || ls /dev/serial/by-id; } 2>/dev/null | grep -q 'SID[ _]bridge' && echo -sidengine 9)
vice-run:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data -sidengine 9 $(ARGS)
vice-scope:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data $(BRIDGE) -scopevideo $(ARGS)
vice-game:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data $(BRIDGE) -scopevideo -scopevideomode 2 $(ARGS)

.PHONY: build flash monitor clean check fake midi vice vice-run vice-scope vice-game
