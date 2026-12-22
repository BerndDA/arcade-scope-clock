# The firmware and the host checks of its platform-free parts.
#   make build    compile: build/scope_clock.uf2 (Pico SDK from env.sh, external drive)
#                 for the DG7-74A (option C); TUBE=DG7-32 for the DG7-32 (kept until TUBE=DG7-74A)
#   make flash    compile and load onto the Pico (a running board is rebooted into BOOTSEL)
#                 SID=SIDKICK: a SIDKick pico in the SID board's socket (SID=BOARD, the default, is for
#                 a real SID there). Kept in the build folder, as TUBE=
#   make sidkick  the same firmware for a bare Pico 2 W with a SIDKick pico wired straight to it
#                 (build-sidkick/scope_clock.uf2; make flash-sidkick loads it). TUBE= as for build
#   make tunes    the .sid files in tunes/ to the flash, for SID TUNES (replaces the ones there)
#   make random-tunes  N random tunes from HVSC into tunes/random/, then make tunes (N=20, FROM=MUSICIANS)
#   make top-tunes     the 100 classics in tools/top_tunes.txt into tunes/top/, then make tunes
#   make comics   the xkcd comics in tools/comics.txt, converted, to the flash, for COMICS (replaces them)
#   make giana D64=game.d64   The Great Giana Sisters from your own disk image to the flash, for
#                 GIANA SISTERS. D64= only the first time, or for another image
#   make bubble D64=game.d64  Bubble Bobble, level 1, the same way, for BUBBLE BOBBLE
#   make vectrex  the Vectrex's BIOS and cartridges from build/vectrex/ (bios.bin, carts/*) to the flash, for
#                 VECTREX (BIOS=..., CARTS="a.bin b.vec" for others)
#   make gameboy  the Game Boy cartridges in build/gameboy/ (*.gb) to the flash, for GAME BOY (CARTS="a.gb b.gb" for others)
#   make monitor  the Pico's serial console here; Ctrl+C stops (PORT=/dev/cu.usbmodem... to pick one)
#   make viewer   the picture and the sound in Chrome (simulator/pico.html on localhost); Ctrl+C stops
#   make flash CLIP=1   with @digi's test clip (474 KB of flash; kept in the build folder, CLIP=0 goes back)
#   make clip     that clip again: digi/clip.raw (macOS say), then make flash CLIP=1
#   make ard      Das Erste live for the VIDEO scene, over Wi-Fi, the sound on the clock's SID, a window on the Mac;
#   make zdf      ZDF. The clock switches to VIDEO by itself. ARGS= adds options
#                 (all of them: tools/play.js), also several together:
#                   ARGS=--lines             lines to and fro instead of rings: a square picture
#                   ARGS="--lines --wide"    the whole 16:9 picture
#                   ARGS="--rings 192"       less flicker, less detail (default 256)
#                   ARGS="--gamma 1.2"       dark greys brighter; 2.0: darker (default 1.6)
#                   ARGS=--tube              the DG7-74A tube instead of a scope
#                   ARGS="--ip 192.168.178.140"    the clock's address, if it isn't found
#   make play V=clip.mp4    a video file, the same; V=life: Conway's game of life, V=test: a test card,
#                 V=grid ARGS=--lines: a double image? left/right arrow keys until it's gone, then
#                 ARGS="--lines --phase -1.0" with the value it printed (default -1.2)
#   make check    host test of stream.c and vfill.c, no Pico needed
#   make preview  the menu, @cal and @strokes as the beam draws them
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc/output -Isrc/sound -Isrc/scenes -Isrc/system -I../common/scope

check: build-host/stream_test build-host/vfill_test
	build-host/stream_test
	build-host/vfill_test

build-host/stream_test: test/stream_test.c src/output/stream.c src/output/stream.h ../common/scope/dlist.c
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/stream_test.c src/output/stream.c ../common/scope/dlist.c -lm

build-host/vfill_test: test/vfill_test.c src/output/vfill.c src/output/vfill.h src/output/stream.c src/output/stream.h
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/vfill_test.c src/output/vfill.c src/output/stream.c -lm

# TUBE=DG7-32 (or DG7-74A, the default) picks the tube, SID=SIDKICK (or BOARD, the default) the SID's
# bus, CLIP=1 (or 0, the default) adds @digi's test clip, WINDOW=5 (or 0, the default) lights lines only
# near their middle (@strokes' WINDOW, in the scenes); the build folder keeps them for the next builds
TUBE ?=
SID ?=
CLIP ?=
WINDOW ?=
WINDOW_BRIGHT ?=
build:
	. ./env.sh && { [ -f build/build.ninja ] && [ -z "$(TUBE)$(SID)$(CLIP)$(WINDOW)$(WINDOW_BRIGHT)" ] || cmake -B build $(if $(TUBE),-DTUBE=$(TUBE)) $(if $(SID),-DSID_BUS=$(SID)) $(if $(CLIP),-DCLIP=$(CLIP)) $(if $(WINDOW),-DWINDOW=$(WINDOW)) $(if $(WINDOW_BRIGHT),-DWINDOW_BRIGHT=$(WINDOW_BRIGHT)); } && ninja -C build
	@$(MAKE) --no-print-directory size BIN=build/scope_clock.bin

flash: build
	. ./env.sh && picotool load -x build/scope_clock.uf2 -f

# A bare Pico 2 W with a SIDKick pico on its pins, no 595s (src/sound/sid_bus.c): its own build folder
sidkick:
	. ./env.sh && { [ -f build-sidkick/build.ninja ] && [ -z "$(TUBE)$(CLIP)$(WINDOW)$(WINDOW_BRIGHT)" ] || cmake -B build-sidkick -DSID_BUS=PARALLEL $(if $(TUBE),-DTUBE=$(TUBE)) $(if $(CLIP),-DCLIP=$(CLIP)) $(if $(WINDOW),-DWINDOW=$(WINDOW)) $(if $(WINDOW_BRIGHT),-DWINDOW_BRIGHT=$(WINDOW_BRIGHT)); } && ninja -C build-sidkick
	@$(MAKE) --no-print-directory size BIN=build-sidkick/scope_clock.bin

# The firmware ends below VECTREX's ROMs, the lowest of what is loaded apart (VECTREX_OFFSET in src/scenes/vectrex_scene.h)
size:
	@n=$$(stat -f %z $(BIN)); if [ $$n -gt 1376256 ]; then echo "$(BIN): $$n bytes, over the 1376256 below VECTREX's ROMs"; exit 1; fi; echo "$(BIN): $$n bytes of 1376256"

flash-sidkick: sidkick
	. ./env.sh && picotool load -x build-sidkick/scope_clock.uf2 -f

ARGS ?=
ard zdf:
	node tools/play.js $@ --mac $(ARGS)

V ?= test
play:
	node tools/play.js $(V) --mac $(ARGS)

PORT ?=
monitor:
	python3 tools/monitor.py $(PORT)

# The Mac viewer: Web Serial and the sound's AudioWorklet need a secure page, so localhost, not file://
VIEWER_PORT ?= 8765
viewer:
	@echo "http://localhost:$(VIEWER_PORT)/pico.html in Chrome; Ctrl+C stops the server"
	@(sleep 1; open -a "Google Chrome" http://localhost:$(VIEWER_PORT)/pico.html) &
	python3 -m http.server $(VIEWER_PORT) --bind 127.0.0.1 --directory ../../simulator

# Tunes: from 2 MB (TUNES_OFFSET in src/sound/tunes.h) up to GAME BOY's cartridges, 0xF0000 bytes
tunes:
	@mkdir -p build
	python3 tools/pack_tunes.py tunes build/tunes.bin 0xF0000
	. ./env.sh && picotool load build/tunes.bin -t bin -o 0x10200000 -f

# GIANA SISTERS: the state of a C64 that has loaded the game and reached stage 1, taken from our own emulator
# (../common/giana), at 1.625 MB (GIANA_OFFSET in src/scenes/giana.h)
GIANA = ../../build/orbit-game/giana.c64
D64 ?=
giana-state:
	@[ -n "$(D64)" ] || [ -f $(GIANA) ] || { echo 'the first time it needs your disk image: make giana D64="GIANA SISTERS.D64"'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/giana && mkdir -p $(dir $(GIANA)) && ../common/giana/build-host/giana_state "$(D64)" $(GIANA); }

giana: giana-state
	. ./env.sh && picotool load $(GIANA) -t bin -o 0x101A0000 -f

# BUBBLE BOBBLE: the same for level 1 (../common/bubble), in the 68 KB below (BUBBLE_OFFSET in src/scenes/bubble.h)
BUBBLE = ../../build/orbit-game/bubble.c64
bubble-state:
	@[ -n "$(D64)" ] || [ -f $(BUBBLE) ] || { echo 'the first time it needs your disk image: make bubble D64=Bubble_Bobble.d64'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/bubble && mkdir -p $(dir $(BUBBLE)) && ../common/bubble/build-host/bubble_state "$(D64)" $(BUBBLE); }

bubble: bubble-state
	. ./env.sh && picotool load $(BUBBLE) -t bin -o 0x1018F000 -f

# VECTREX: the BIOS and the cartridges (your own files, not in the repo) packed into the 252 KB below
# BUBBLE BOBBLE (VECTREX_OFFSET in src/scenes/vectrex_scene.h)
VXDIR = ../../build/vectrex
BIOS ?= $(VXDIR)/bios.bin
CARTS ?= $(sort $(wildcard $(VXDIR)/carts/*))
vectrex:
	@[ -f "$(BIOS)" ] || { echo 'the Vectrex BIOS first: build/vectrex/bios.bin (8 KB), cartridges in build/vectrex/carts/ (or BIOS=..., CARTS=...)'; exit 1; }
	python3 tools/vectrex_pack.py $(VXDIR)/vectrex.bin "$(BIOS)" $(CARTS)
	. ./env.sh && picotool load $(VXDIR)/vectrex.bin -t bin -o 0x10150000 -f

# GAME BOY: the cartridges (your own files, not in the repo) packed into the 1072 KB above the tunes
# (GAMEBOY_OFFSET in src/scenes/gameboy_scene.h)
GBDIR = ../../build/gameboy
gameboy: CARTS = $(sort $(wildcard $(GBDIR)/*.gb $(GBDIR)/*.gbc))
gameboy:
	@[ -n "$(CARTS)" ] || { echo 'cartridges (*.gb) in build/gameboy/ first (or CARTS="a.gb b.gb")'; exit 1; }
	@mkdir -p $(GBDIR)
	python3 tools/gameboy_pack.py $(GBDIR)/gameboy.bin $(CARTS)
	. ./env.sh && picotool load $(GBDIR)/gameboy.bin -t bin -o 0x102F0000 -f

# Comics: converted on this Mac (simulator/tools/comic.js, macOS's text recognition, autotrace if
# there), packed into 256 KB at 1.75 MB (COMICS_OFFSET in src/scenes/comics.h, below the tunes)
comics:
	@mkdir -p build
	node tools/pack_comics.js tools/comics.txt build/comics.bin 0x40000
	. ./env.sh && picotool load build/comics.bin -t bin -o 0x101C0000 -f

clip:
	python3 tools/make_clip.py

# Random tunes from the High Voltage SID Collection (a mirror; tools/random_tunes.py), checked with
# the simulator's emulator, then to the flash with the ones in tunes/ itself. FROM: MUSICIANS, GAMES, DEMOS, ALL
N ?= 20
FROM ?= MUSICIANS
random-tunes:
	python3 tools/random_tunes.py $(N) $(FROM)
	$(MAKE) tunes

# A hand-picked list of 100 classics (edit tools/top_tunes.txt), the same way
top-tunes:
	python3 tools/random_tunes.py --list tools/top_tunes.txt
	$(MAKE) tunes

# The menu as the beam would draw it: build-host/menu-1..3.png, the second and third
# also as docs/menu.png and docs/menu-settings.png for the README, and @cal's picture as docs/cal.png (needs rsvg-convert)
preview: build-host/preview
	build-host/preview
	for n in 1 2 3; do rsvg-convert build-host/menu-$$n.svg -o build-host/menu-$$n.png; done
	cp build-host/menu-2.png docs/menu.png
	cp build-host/menu-3.png docs/menu-settings.png
	rsvg-convert build-host/cal.svg -o docs/cal.png
	rsvg-convert build-host/strokes.svg -o docs/strokes.png

build-host/preview: test/preview.c src/scenes/menu.c src/scenes/menu.h src/output/calib.c src/output/calib.h src/output/strokes.c src/output/strokes.h src/output/spirals.c src/output/spirals.h src/output/stream.c $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/preview.c src/scenes/menu.c src/output/calib.c src/output/strokes.c src/output/spirals.c src/output/stream.c $(wildcard ../common/scope/*.c) -lm

clean:
	rm -rf build-host build build-sidkick

.PHONY: ard zdf play check build flash sidkick flash-sidkick size comics giana giana-state bubble bubble-state vectrex gameboy clip tunes random-tunes top-tunes monitor viewer preview clean
