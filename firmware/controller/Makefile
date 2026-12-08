# The firmware and the host checks of its platform-free parts.
#   make build    compile: build/scope_clock.uf2 (Pico SDK from env.sh, external drive)
#   make flash    compile and load onto the Pico (a running board is rebooted into BOOTSEL)
#   make tunes    the .sid files in tunes/ to the flash, for SID TUNES (replaces the ones there)
#   make monitor  the Pico's serial console here; Ctrl+C stops (PORT=/dev/cu.usbmodem... to pick one)
#   make check    host test of stream.c, no Pico needed
#   make preview  the menu as the beam draws it
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc -I../common/scope

check: build-host/stream_test
	build-host/stream_test

build-host/stream_test: test/stream_test.c src/stream.c src/stream.h ../common/scope/dlist.c
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/stream_test.c src/stream.c ../common/scope/dlist.c -lm

build:
	. ./env.sh && { [ -f build/build.ninja ] || cmake -B build; } && ninja -C build

flash: build
	. ./env.sh && picotool load -x build/scope_clock.uf2 -f

PORT ?=
monitor:
	python3 tools/monitor.py $(PORT)

# Tunes: from 2 MB (TUNES_OFFSET in src/tunes.h) up to the settings' sector, 0x1FC000 bytes
tunes:
	@mkdir -p build
	python3 tools/pack_tunes.py tunes build/tunes.bin 0x1FC000
	. ./env.sh && picotool load build/tunes.bin -t bin -o 0x10200000 -f

# The menu as the beam would draw it: build-host/menu-1..3.png, the third also
# as docs/menu.png for the README (needs rsvg-convert)
preview: build-host/preview
	build-host/preview
	for n in 1 2 3; do rsvg-convert build-host/menu-$$n.svg -o build-host/menu-$$n.png; done
	cp build-host/menu-3.png docs/menu.png

build-host/preview: test/preview.c src/menu.c src/menu.h $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/preview.c src/menu.c $(wildcard ../common/scope/*.c) -lm

clean:
	rm -rf build-host && rm -rf build

.PHONY: check build flash tunes monitor preview clean
