# The firmware and the host checks of its platform-free parts.
#   make build    compile: build/scope_clock.uf2 (Pico SDK from env.sh, external drive)
#                 for the DG7-74A (option C); TUBE=DG7-32 for the DG7-32 (kept until TUBE=DG7-74A)
#   make flash    compile and load onto the Pico (a running board is rebooted into BOOTSEL)
#                 SID=SIDKICK: a SIDKick pico in the SID board's socket (SID=BOARD, the default, is for
#                 a real SID there). Kept in the build folder, as TUBE=
#   make sidkick  the same firmware for a bare Pico 2 W with a SIDKick pico wired straight to it
#                 (build-sidkick/scope_clock.uf2; make flash-sidkick loads it). TUBE= as for build
#   make ls       the files on the clock (tunes, ROMs, games, comics), over USB while it runs, as all these:
#   make put FILE=game.gb   one more; make rm NAME="gameboy/TETRIS" takes it away
#   make serve    tunes/, the comics and build/spc/'s songs from this Mac over HTTP, for the clock (tools/serve.py; FILES="a.sid dir" for others)
#   make tunes    the .sid files in tunes/ to the flash, for SID TUNES (replaces the ones there)
#   make random-tunes  N random tunes from HVSC into tunes/random/, then make tunes (N=20, FROM=MUSICIANS)
#   make top-tunes     the 100 classics in tools/top_tunes.txt into tunes/top/, then make tunes
#   make snes-tunes  the SNES' songs (.spc) in build/spc/ that tools/snes_songs.txt names, for SNES TUNES (SONGS=dir: all of a
#                 folder's); it needs the SIDKick with our SNES firmware (../sidkick)
#   make comics   the xkcd comics in tools/comics.txt, converted, to the flash, for COMICS (replaces them)
#   make comics-pack  only into build/comics.bin, for make serve
#   make giana D64=game.d64   The Great Giana Sisters from your own disk image to the flash, for
#                 GIANA SISTERS. D64= only the first time, or for another image
#   make bubble D64=game.d64  Bubble Bobble, level 1, the same way, for BUBBLE BOBBLE
#   make frogger D64=game.d64  Frogger (1983), the same way, for FROGGER; it takes the C64's ROMs from our VICE
#                 (make vice in ../vice; ROMS=dir for others)
#   make boulder D64=game.d64  Boulder Dash, the same way, for BOULDER DASH (the ROMs stay on the Mac)
#   make thrust D64=game.d64   Thrust, the same way, for THRUST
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
#   make check    host test of stream.c, vfill.c and SNES TUNES, no Pico needed
#   make snes-still SONG=file.spc AT=20  SNES TUNES' picture of a song, build-host/snes-still.png
#   make preview  the menu, @cal and @strokes as the beam draws them
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc/output -Isrc/sound -Isrc/scenes -Isrc/system -I../common/scope

check: build-host/remote_test build-host/stream_test build-host/vfill_test build-host/snes_test build-host/snes.alb
	build-host/stream_test
	build-host/vfill_test
	build-host/snes_test build-host/snes.alb --spc build-host/song.spc
	python3 test/serve_test.py
	build-host/remote_test > build-host/remote_test.log || { tail -3 build-host/remote_test.log; exit 1; }; tail -1 build-host/remote_test.log

# SNES TUNES with sid_bus.c, simulated hardware and a SIDKick's model, on a song of our own; your own songs:
# build-host/snes_test ALBUM (tools/spc_album.py ALBUM *.spc)
SNES = ../common/snes
build-host/snes_test: test/snes_test.c src/system/remote.c src/system/remote.h test/fake/fake.h src/scenes/snes_tunes.c src/sound/sid_bus.c src/sound/sid_bus.h $(wildcard $(SNES)/*.c $(SNES)/*.h)
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -DSPC_DIRTY -Itest/fake $(filter -I%,$(CFLAGS)) -I$(SNES) -I../common/store '-DMODE_VAR(x)=' -o $@ test/snes_test.c src/system/remote.c $(addprefix $(SNES)/,stune.c salbum.c sdsp.c slink.c schip.c spc.c svoices.c) -lm
build-host/snes.alb: tools/spc_album.py $(SNES)/test/song.py
	@mkdir -p build-host
	@python3 $(SNES)/test/song.py build-host/song.spc
	python3 tools/spc_album.py $@ build-host/song.spc build-host/song.spc build-host/song.spc

# SID TUNES, COMICS and the notes from the server, on a simulated network
build-host/remote_test: test/remote_test.c src/sound/tunes.c src/scenes/comics.c src/scenes/comics.h src/system/remote.c src/system/remote.h src/system/notes.c src/system/notes.h src/system/fetch.h src/system/settings.h ../common/scope/comic.c ../common/c64/c64.c ../common/c64/cpu6502.c
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Wno-initializer-overrides -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/c64 -I../common/sound -I../common/store -o $@ test/remote_test.c ../common/c64/c64.c ../common/sound/sid_env.c ../common/scope/comic.c -lm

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
	. ./env.sh && picotool load -u -v -x build/scope_clock.uf2 -f

# A bare Pico 2 W with a SIDKick pico on its pins, no 595s (src/sound/sid_bus.c): its own build folder
sidkick:
	. ./env.sh && { [ -f build-sidkick/build.ninja ] && [ -z "$(TUBE)$(CLIP)$(WINDOW)$(WINDOW_BRIGHT)" ] || cmake -B build-sidkick -DSID_BUS=PARALLEL $(if $(TUBE),-DTUBE=$(TUBE)) $(if $(CLIP),-DCLIP=$(CLIP)) $(if $(WINDOW),-DWINDOW=$(WINDOW)) $(if $(WINDOW_BRIGHT),-DWINDOW_BRIGHT=$(WINDOW_BRIGHT)); } && ninja -C build-sidkick
	@$(MAKE) --no-print-directory size BIN=build-sidkick/scope_clock.bin

# The firmware ends below the files (STORE_OFFSET in src/system/files.h)
size:
	@n=$$(stat -f %z $(BIN)); if [ $$n -gt 1376256 ]; then echo "$(BIN): $$n bytes, over the 1376256 below the files"; exit 1; fi; echo "$(BIN): $$n bytes of 1376256"
	@python3 tools/mode_ram.py $(BIN:.bin=.elf.map)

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

# The files in the flash (src/system/files.h): over USB while the clock runs, only what is new or changed.
# make monitor must be closed; the viewer lends the port (tools/port_loan.py)
SPCDIR = ../../build/spc
STORE = python3 tools/store.py $(if $(PORT),--port $(PORT))
ls:
	$(STORE) ls

FILE ?=
put:
	@[ -n "$(FILE)" ] || { echo 'make put FILE=game.gb (or .sid, .vec, ...); several: FILE="a.gb b.sid"'; exit 1; }
	$(STORE) put $(FILE)

NAME ?=
rm:
	@[ -n "$(NAME)" ] || { echo 'make rm NAME="gameboy/TETRIS", as make ls shows it; NAME="tunes/*" for all of a kind'; exit 1; }
	$(STORE) rm "$(NAME)"

FILES ?=
serve:
	python3 tools/serve.py $(FILES)

tunes:
	@[ -d tunes ] || { echo '.sid files in tunes/ first'; exit 1; }
	$(STORE) sync tunes tunes

# SNES TUNES: the songs (.spc, your own files, not in the repo) in build/spc, a game an album; exactly these on the clock
# (SONGS=dir, or several files; in a list, tools/snes_songs.txt)
SONGS ?=
snes-tunes:
	$(STORE) sync spc $(if $(SONGS),$(SONGS),--list tools/snes_songs.txt $(SPCDIR))

# GIANA SISTERS: the state of a C64 that has loaded the game and reached stage 1, taken from our own emulator
# (../common/giana)
GIANA = ../../build/orbit-game/giana.c64
D64 ?=
giana-state:
	@[ -n "$(D64)" ] || [ -f $(GIANA) ] || { echo 'the first time it needs your disk image: make giana D64="GIANA SISTERS.D64"'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/giana && mkdir -p $(dir $(GIANA)) && ../common/giana/build-host/giana_state "$(D64)" $(GIANA); }

giana: giana-state
	$(STORE) put $(GIANA)

# BUBBLE BOBBLE: the same for level 1 (../common/bubble)
BUBBLE = ../../build/orbit-game/bubble.c64
bubble-state:
	@[ -n "$(D64)" ] || [ -f $(BUBBLE) ] || { echo 'the first time it needs your disk image: make bubble D64=Bubble_Bobble.d64'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/bubble && mkdir -p $(dir $(BUBBLE)) && ../common/bubble/build-host/bubble_state "$(D64)" $(BUBBLE); }

bubble: bubble-state
	$(STORE) put $(BUBBLE)

# FROGGER: the same (../common/frogger). It is compiled BASIC, so the C64's BASIC and KERNAL ROM go along: from our VICE
FROGGER = ../../build/orbit-game/frogger.c64
ROMS ?= ../vice/build-vice/data/C64
frogger-state:
	@[ -n "$(D64)" ] || [ -f $(FROGGER) ] || { echo 'the first time it needs your disk image: make frogger D64=../vice/d64/frogger.d64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/frogger && mkdir -p $(dir $(FROGGER)) && ../common/frogger/build-host/frogger_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(FROGGER); }

frogger: frogger-state
	$(STORE) put $(FROGGER)

# BOULDER DASH: the same (../common/boulder); only the way to its title needs the ROMs, they stay on the Mac
BOULDER = ../../build/orbit-game/boulder.c64
boulder-state:
	@[ -n "$(D64)" ] || [ -f $(BOULDER) ] || { echo 'the first time it needs your disk image: make boulder D64=../vice/d64/Boulder_Dash.d64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/boulder && mkdir -p $(dir $(BOULDER)) && ../common/boulder/build-host/boulder_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(BOULDER); }

boulder: boulder-state
	$(STORE) put $(BOULDER)

# THRUST: the same (../common/thrust), the ROMs only for the way to its title
THRUST = ../../build/orbit-game/thrust.c64
thrust-state:
	@[ -n "$(D64)" ] || [ -f $(THRUST) ] || { echo 'the first time it needs your disk image: make thrust D64=../vice/d64/Thrust.D64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/thrust && mkdir -p $(dir $(THRUST)) && ../common/thrust/build-host/thrust_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(THRUST); }

thrust: thrust-state
	$(STORE) put $(THRUST)

# VECTREX: the BIOS and the cartridges (your own files, not in the repo) exactly
# these on the clock
VXDIR = ../../build/vectrex
BIOS ?= $(VXDIR)/bios.bin
CARTS ?= $(sort $(wildcard $(VXDIR)/carts/*))
vectrex:
	@[ -f "$(BIOS)" ] || { echo 'the Vectrex BIOS first: build/vectrex/bios.bin (8 KB), cartridges in build/vectrex/carts/ (or BIOS=..., CARTS=...)'; exit 1; }
	$(STORE) sync vectrex,bios "$(BIOS)" $(CARTS)

# GAME BOY: the cartridges (your own files, not in the repo) exactly these
# on the clock (make put FILE=... adds one)
GBDIR = ../../build/gameboy
gameboy: CARTS = $(sort $(wildcard $(GBDIR)/*.gb $(GBDIR)/*.gbc))
gameboy:
	@[ -n "$(CARTS)" ] || { echo 'cartridges (*.gb) in build/gameboy/ first (or CARTS="a.gb b.gb")'; exit 1; }
	$(STORE) sync gameboy $(CARTS)

# Comics: converted on this Mac (simulator/tools/comic.js, macOS's text recognition, autotrace if
# there), packed into one file
comics-pack:
	@mkdir -p build
	node tools/pack_comics.js tools/comics.txt build/comics.bin

comics: comics-pack
	$(STORE) put build/comics.bin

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
# SNES TUNES' picture of a song after AT seconds: build-host/snes-still.png
AT ?= 20
SONG ?=
snes-still: build-host/snes_still
	@[ -n "$(SONG)" ] || { echo 'make snes-still SONG=file.spc AT=20'; exit 1; }
	@build-host/snes_still "$(SONG)" $(AT) build-host/snes-still.svg && rsvg-convert build-host/snes-still.svg -o build-host/snes-still.png
build-host/snes_still: test/snes_still.c test/svg.h $(wildcard $(SNES)/*.c $(SNES)/*.h ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -I$(SNES) -I../common/scope -o $@ test/snes_still.c $(addprefix $(SNES)/,stune.c sdsp.c spc.c svoices.c) $(wildcard ../common/scope/*.c) -lm

preview: build-host/preview
	build-host/preview
	for n in 1 2 3; do rsvg-convert build-host/menu-$$n.svg -o build-host/menu-$$n.png; done
	cp build-host/menu-2.png docs/menu.png
	cp build-host/menu-3.png docs/menu-settings.png
	rsvg-convert build-host/cal.svg -o docs/cal.png
	rsvg-convert build-host/strokes.svg -o docs/strokes.png
	rsvg-convert build-host/snes.svg -o docs/snes-tunes.png

build-host/preview: test/preview.c test/svg.h src/scenes/menu.c src/scenes/menu.h src/output/calib.c src/output/calib.h src/output/strokes.c src/output/strokes.h src/output/spirals.c src/output/spirals.h src/output/stream.c $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/preview.c src/scenes/menu.c src/output/calib.c src/output/strokes.c src/output/spirals.c src/output/stream.c $(wildcard ../common/scope/*.c) -lm

clean:
	rm -rf build-host build build-sidkick

.PHONY: ls put rm serve ard zdf play check build flash sidkick flash-sidkick size comics comics-pack giana giana-state bubble bubble-state frogger frogger-state boulder boulder-state thrust thrust-state vectrex gameboy clip tunes random-tunes top-tunes monitor viewer preview clean
