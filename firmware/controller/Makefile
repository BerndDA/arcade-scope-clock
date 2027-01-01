# The firmware and the host checks of its platform-free parts.
#   make build    compile: build/scope_clock.uf2 (Pico SDK from env.sh, external drive)
#                 for the DG7-74A (option C); TUBE=DG7-32 for the DG7-32 (kept until TUBE=DG7-74A)
#   make flash    compile and load onto the Pico (a running board is rebooted into BOOTSEL)
#                 SID=SIDKICK: a SIDKick pico in the SID board's socket (SID=BOARD, the default, is for
#                 a real SID there). Kept in the build folder, as TUBE=
#   make sidkick  the same firmware for a bare Pico 2 W with a SIDKick pico wired straight to it
#                 (build-sidkick/scope_clock.uf2; make flash-sidkick loads it). TUBE= as for build
#   make serve    everything the clock plays, from this Mac over HTTP (tools/serve.py): what is in server/ at the repo's root,
#                 of its spc/ the songs that tools/snes_songs.txt names; on the clock, once: @server HOST. FILES="a.sid dir" for others
#                 PLACE=Berlin, once: WEATHER's place, kept in server/weather.txt (or PLACE="52.52 13.41")
#   make random-tunes  N random tunes from HVSC into server/tunes/random/ (N=20, FROM=MUSICIANS)
#   make top-tunes     the 100 classics in tools/top_tunes.txt into server/tunes/top/
#   make comics   the xkcd comics in tools/comics.txt, converted, into server/comics.bin
#   make giana D64=game.d64    The Great Giana Sisters from your own disk image, for GIANA SISTERS, into server/c64
#   make bubble D64=game.d64   Bubble Bobble, level 1, the same way, for BUBBLE BOBBLE
#   make frogger D64=game.d64  Frogger (1983), the same way, for FROGGER; it takes the C64's ROMs from our VICE
#                 (make vice in ../vice; ROMS=dir for others)
#   make boulder D64=game.d64  Boulder Dash, the same way, for BOULDER DASH (the ROMs stay on the Mac)
#   make thrust D64=game.d64   Thrust, the same way, for THRUST
#                 VECTREX: your files in server/vectrex/ (bios.bin, carts/*); GAME BOY: in server/gameboy/ (*.gb, up to 128 KB)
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
#   make check    host test of stream.c, vfill.c, SNES TUNES and MOD TUNES, no Pico needed
#   make snes-still SONG=file.spc AT=20  SNES TUNES' picture of a song, build-host/snes-still.png
#   make xm-same XM=folder   how small tools/xm.py makes FastTracker's songs, and whether they still sound the same
#   make mod-still MOD=file AT=20   MOD TUNES' picture (.mod or .xm) of a song, build-host/mod-still.png
#   make preview  the menu, @cal and @strokes as the beam draws them
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc/output -Isrc/sound -Isrc/scenes -Isrc/system -I../common/crazy -I../common/scope

check: build-host/sidkick.so build-host/weather_test build-host/remote_test build-host/stream_test build-host/vfill_test build-host/snes_test build-host/snes_wire_test build-host/song.spc build-host/roms_test build-host/fill_test build-host/times_test build-host/keep_test build-host/mod_test build-host/menu_test build-host/install_test build-host/brightness_test build-host/stations_test build-host/encoder_test
	build-host/menu_test
	build-host/encoder_test
	build-host/weather_test
	build-host/brightness_test
	build-host/stations_test tools/radio.m3u
	build-host/install_test > build-host/install_test.log || { tail -1 build-host/install_test.log; exit 1; }; tail -1 build-host/install_test.log
	build-host/stream_test
	build-host/vfill_test
	build-host/snes_test build-host/song.spc build-host/snes-view
	build-host/snes_wire_test build-host/song.spc
	$(MAKE) -C ../common/mod check
	for s in song.mod song.xmc song4.xmc; do build-host/mod_test ../common/mod/build-host/$$s build-host/$$s.svg > build-host/mod_test.log || { tail -3 build-host/mod_test.log; exit 1; }; tail -1 build-host/mod_test.log; done
	node ../../simulator/tools/snes-check.js build-host/snes-view
	build-host/roms_test > build-host/roms_test.log || { tail -3 build-host/roms_test.log; exit 1; }; tail -1 build-host/roms_test.log
	build-host/times_test
	build-host/fill_test > build-host/fill_test.log || { tail -2 build-host/fill_test.log; exit 1; }; tail -1 build-host/fill_test.log
	build-host/keep_test
	[ ! -f ../sidkick/build/flash.bin ] || python3 test/sidkick_test.py build-host/sidkick.so ../sidkick/build/flash.bin ../sidkick/build/skpico-0.31.bin ../../build/sidkick/sidkick-original.bin
	python3 test/serve_test.py
	python3 test/xm_test.py
	build-host/remote_test > build-host/remote_test.log || { tail -3 build-host/remote_test.log; exit 1; }; tail -1 build-host/remote_test.log

# SNES TUNES with sid_bus.c, simulated hardware and a SIDKick's model, on a song of our own (or another: build-host/snes_test FILE.spc)
SNES = ../common/snes
build-host/snes_test: test/snes_test.c src/system/viewer.c src/system/viewer.h src/system/remote.c src/system/remote.h test/fake/fake.h src/scenes/snes_tunes.c src/sound/sid_bus.c src/sound/sid_bus.h $(wildcard $(SNES)/*.c $(SNES)/*.h)
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -DSPC_DIRTY -Itest/fake $(filter -I%,$(CFLAGS)) -I$(SNES) '-DMODE_VAR(x)=' -o $@ test/snes_test.c src/system/viewer.c ../common/scope/dlist.c src/system/remote.c src/system/crc32.c $(addprefix $(SNES)/,stune.c sdsp.c slink.c schip.c spc.c svoices.c) -lm
# the same with the SIDKick's wire back
build-host/snes_wire_test: test/snes_test.c src/system/viewer.c src/system/viewer.h src/system/remote.c src/system/remote.h test/fake/fake.h src/scenes/snes_tunes.c src/sound/sid_bus.c src/sound/sid_bus.h $(wildcard $(SNES)/*.c $(SNES)/*.h)
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -DSPC_DIRTY -Itest/fake $(filter -I%,$(CFLAGS)) -I$(SNES) '-DMODE_VAR(x)=' -DSID_BUS_WIRE -o $@ test/snes_test.c src/system/viewer.c ../common/scope/dlist.c src/system/remote.c src/system/crc32.c $(addprefix $(SNES)/,stune.c sdsp.c slink.c schip.c spc.c svoices.c) -lm
# an update of the SIDKick over the bus: the Mac's tool, the clock's end and the updater's (test/sidkick_test.py)
build-host/sidkick.so: test/sidkick_host.c test/fake/fake.h src/sound/sidkick.c src/sound/sidkick.h src/sound/sidkick_server.c src/sound/sidkick_server.h src/sound/sid_bus.c src/sound/sid_bus.h ../sidkick/src/update.c ../sidkick/src/update.h ../sidkick/src/pulse.h $(SNES)/sload.h $(SNES)/slink.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wno-unused-function -shared -fPIC -Itest/fake $(filter -I%,$(CFLAGS)) -I$(SNES) -o $@ test/sidkick_host.c ../sidkick/src/update.c src/system/crc32.c
# the update card: build-host/sidkick.png
sidkick-stills:
	@mkdir -p build-host
	cc $(CFLAGS) -I../common/snes -o build-host/sidkick_still test/sidkick_still.c src/scenes/sidkick_card.c $(wildcard ../common/scope/*.c) -lm
	build-host/sidkick_still
	(echo "<svg xmlns='http://www.w3.org/2000/svg' width='1920' height='480'>"; for n in 1 2 3 4; do echo "<g transform='translate($$((n * 480 - 480)) 0)'>"; cat build-host/sidkick-$$n.svg; echo "</g>"; done; echo "</svg>") > build-host/sidkick.svg
	rsvg-convert build-host/sidkick.svg -o build-host/sidkick.png
# the card of the copy to the USB stick: build-host/fill.png
fill-stills:
	@mkdir -p build-host
	cc $(CFLAGS) -o build-host/fill_still test/fill_still.c src/scenes/fill_card.c $(wildcard ../common/scope/*.c) -lm
	build-host/fill_still
	(echo "<svg xmlns='http://www.w3.org/2000/svg' width='1440' height='960'>"; for n in 0 1 2 3 4 5; do echo "<g transform='translate($$((n % 3 * 480)) $$((n / 3 * 480)))'>"; cat build-host/fill-$$n.svg; echo "</g>"; done; echo "</svg>") > build-host/fill.svg
	rsvg-convert build-host/fill.svg -o build-host/fill.png
build-host/song.spc: $(SNES)/test/song.py
	@mkdir -p build-host
	python3 $< $@

# MOD TUNES from the server to the bus, and its picture (build-host/song.*.svg)
build-host/mod_test: test/mod_test.c test/stick_sim.h src/system/keep.h src/sound/stick.h test/svg.h src/scenes/mod_tunes.c src/scenes/mod_tunes.h src/scenes/dac_menu.c src/scenes/dac_menu.h src/sound/digi_play.c src/sound/digi_play.h src/system/remote.c src/system/remote.h $(wildcard ../common/mod/*.c ../common/mod/*.h) ../common/scope/tracker.c ../common/scope/scope.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -DSID_KICK -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/mod -I../common/snes -I../common/sound '-DMODE_VAR(x)=' -o $@ test/mod_test.c src/scenes/dac_menu.c src/sound/digi_play.c src/system/remote.c src/system/crc32.c $(addprefix ../common/mod/,mod.c xmc.c song.c told.c) ../common/snes/sfile.c ../common/sound/digi.c ../common/sound/digi_levels.c $(wildcard ../common/scope/*.c) -lm

# tools/xm.py: do the songs in XM (a folder) sound the same after it? (brew install libxmp)
XM ?= ../../server/mod/xm
xm-same: build-host/xm_same
	python3 tools/xm.py --xm build-host/xm $(XM)/*.xm
	for f in $(XM)/*.xm; do build-host/xm_same "$$f" "build-host/xm/$$(basename "$$f")"; done
build-host/xm_same: test/xm_same.c
	@mkdir -p build-host
	cc -O2 -Wall -o $@ test/xm_same.c $(shell pkg-config --cflags --libs libxmp 2>/dev/null)

# MOD TUNES' picture of a song after AT seconds: build-host/mod-still.png
MOD ?=
mod-still: build-host/mod_still
	@[ -n "$(MOD)" ] || { echo 'make mod-still MOD=file.mod AT=20'; exit 1; }
	@case "$(MOD)" in *.xm) python3 tools/xm.py --out build-host/xmc "$(MOD)" > /dev/null; f="build-host/xmc/$$(basename "$(MOD)" .xm).xmc";; *) f="$(MOD)";; esac; \
	build-host/mod_still "$$f" $(AT) build-host/mod-still.svg && rsvg-convert build-host/mod-still.svg -o build-host/mod-still.png
build-host/mod_still: test/mod_still.c test/svg.h $(wildcard ../common/mod/*.c ../common/mod/*.h) $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -I../common/mod -I../common/scope -o $@ test/mod_still.c $(addprefix ../common/mod/,mod.c xmc.c song.c) $(wildcard ../common/scope/*.c) -lm

# The games from the server, on a simulated network
build-host/fill_test: test/fill_test.c src/system/fill.c src/system/fill.h src/system/remote.c src/system/remote.h src/sound/stick.h ../common/snes/sfile.h ../common/snes/sback.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/snes '-DMODE_VAR(x)=' -o $@ test/fill_test.c src/system/crc32.c
build-host/roms_test: test/roms_test.c src/system/roms.c src/system/roms.h src/system/remote.c src/system/remote.h src/system/crc32.c src/system/fetch.h src/system/spare.h src/system/mode.h src/system/keep.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Itest/fake $(filter -I%,$(CFLAGS)) '-DMODE_VAR(x)=' -o $@ test/roms_test.c src/system/remote.c src/system/crc32.c

# What the games keep, the clock's side and theirs
build-host/times_test: test/times_test.c src/system/times.c src/system/times.h ../common/boot/carry.h ../common/boot/saves.c ../common/boot/saves.h
	@mkdir -p build-host
	cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/boot -o $@ test/times_test.c

# The same on the stick: power cuts, and when it may be read
build-host/keep_test: test/keep_test.c src/system/keep.c src/system/keep.h ../common/snes/sfile.c ../common/snes/sfile.h
	@mkdir -p build-host
	cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/snes -o $@ test/keep_test.c

# SID TUNES, COMICS and the notes from the server, on a simulated network
build-host/remote_test: test/remote_test.c test/stick_sim.h src/system/keep.h src/sound/stick.h src/sound/tunes.c src/scenes/comics.c src/scenes/comics.h src/system/remote.c src/system/remote.h src/system/notes.c src/system/notes.h src/system/fetch.h src/system/settings.h ../common/scope/comic.c ../common/c64/c64.c ../common/c64/cpu6502.c
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Wno-initializer-overrides -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/c64 -I../common/snes -I../common/sound -o $@ test/remote_test.c src/system/crc32.c ../common/c64/c64.c ../common/sound/sid_env.c ../common/scope/comic.c -lm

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
	$(MAKE) -C ../boot load N=1 BIN=$(CURDIR)/build/scope_clock.bin

# The USB stick for the SIDKick, in this Mac (make stick STICK=/Volumes/NAME), with what make serve serves; ONLY=games: only that list
stick:
	python3 tools/stick_files.py "$(STICK)" $(if $(ONLY),--only $(ONLY))

# A bare Pico 2 W with a SIDKick pico on its pins, no 595s (src/sound/sid_bus.c): its own build folder
sidkick:
	. ./env.sh && { [ -f build-sidkick/build.ninja ] && [ -z "$(TUBE)$(CLIP)$(WINDOW)$(WINDOW_BRIGHT)" ] || cmake -B build-sidkick -DSID_BUS=PARALLEL $(if $(TUBE),-DTUBE=$(TUBE)) $(if $(CLIP),-DCLIP=$(CLIP)) $(if $(WINDOW),-DWINDOW=$(WINDOW)) $(if $(WINDOW_BRIGHT),-DWINDOW_BRIGHT=$(WINDOW_BRIGHT)); } && ninja -C build-sidkick
	@$(MAKE) --no-print-directory size BIN=build-sidkick/scope_clock.bin

# The clock's partition (../boot/partitions.json); a bare Pico's program ends below the settings' sector (src/system/settings.c)
LIMIT = $(if $(findstring sidkick,$(BIN)),4177920,1765376)
size:
	@n=$$(stat -f %z $(BIN)); if [ $$n -gt $(LIMIT) ]; then echo "$(BIN): $$n bytes, over the $(LIMIT) it has"; exit 1; fi; echo "$(BIN): $$n bytes of $(LIMIT)"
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

# Everything from the server; what is new in the folders it finds at its next start
FILES ?=
PLACE ?=
serve:
	@[ -z "$(PLACE)" ] || printf '%s\n' "$(PLACE)" > ../../server/weather.txt
	python3 tools/serve.py $(FILES)

# GIANA SISTERS: the state of a C64 that has loaded the game and reached stage 1, taken from our own emulator
# (../common/giana)
GIANA = ../../server/c64/giana.c64
D64 ?=
giana:
	@[ -n "$(D64)" ] || [ -f $(GIANA) ] || { echo 'the first time it needs your disk image: make giana D64="GIANA SISTERS.D64"'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/giana && mkdir -p $(dir $(GIANA)) && ../common/giana/build-host/giana_state "$(D64)" $(GIANA); }

# BUBBLE BOBBLE: the same for level 1 (../common/bubble)
BUBBLE = ../../server/c64/bubble.c64
bubble:
	@[ -n "$(D64)" ] || [ -f $(BUBBLE) ] || { echo 'the first time it needs your disk image: make bubble D64=Bubble_Bobble.d64'; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/bubble && mkdir -p $(dir $(BUBBLE)) && ../common/bubble/build-host/bubble_state "$(D64)" $(BUBBLE); }

# FROGGER: the same (../common/frogger). It is compiled BASIC, so the C64's BASIC and KERNAL ROM go along: from our VICE
FROGGER = ../../server/c64/frogger.c64
ROMS ?= ../vice/build-vice/data/C64
frogger:
	@[ -n "$(D64)" ] || [ -f $(FROGGER) ] || { echo 'the first time it needs your disk image: make frogger D64=../vice/d64/frogger.d64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/frogger && mkdir -p $(dir $(FROGGER)) && ../common/frogger/build-host/frogger_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(FROGGER); }

# BOULDER DASH: the same (../common/boulder); only the way to its title needs the ROMs, they stay on the Mac
BOULDER = ../../server/c64/boulder.c64
boulder:
	@[ -n "$(D64)" ] || [ -f $(BOULDER) ] || { echo 'the first time it needs your disk image: make boulder D64=../vice/d64/Boulder_Dash.d64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/boulder && mkdir -p $(dir $(BOULDER)) && ../common/boulder/build-host/boulder_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(BOULDER); }

# THRUST: the same (../common/thrust), the ROMs only for the way to its title
THRUST = ../../server/c64/thrust.c64
thrust:
	@[ -n "$(D64)" ] || [ -f $(THRUST) ] || { echo 'the first time it needs your disk image: make thrust D64=../vice/d64/Thrust.D64'; exit 1; }
	@[ -z "$(D64)" ] || [ -f "$(ROMS)/kernal-901227-03.bin" ] || { echo "no C64 ROMs in $(ROMS): make vice in ../vice first, or ROMS=dir"; exit 1; }
	@[ -z "$(D64)" ] || { $(MAKE) --no-print-directory -C ../common/thrust && mkdir -p $(dir $(THRUST)) && ../common/thrust/build-host/thrust_state "$(D64)" "$(ROMS)/basic-901226-01.bin" "$(ROMS)/kernal-901227-03.bin" $(THRUST); }


# Comics: converted on this Mac (simulator/tools/comic.js, macOS's text recognition, autotrace if
# there), packed into one file
comics:
	node tools/pack_comics.js tools/comics.txt ../../server/comics.bin

clip:
	python3 tools/make_clip.py

# Random tunes from the High Voltage SID Collection (a mirror; tools/random_tunes.py), checked with
# the simulator's emulator. FROM: MUSICIANS, GAMES, DEMOS, ALL
N ?= 20
FROM ?= MUSICIANS
random-tunes:
	python3 tools/random_tunes.py $(N) $(FROM)

# All of HVSC the clock plays (HVSC=folder, its C64Music), in lists of their own in server/www: SID TUNES picks at random
HVSC ?= $(HOME)/Downloads/C64Music
hvsc:
	$(MAKE) -C ../common/c64 build-host/sid_test
	python3 tools/hvsc.py "$(HVSC)"

# A hand-picked list of 100 classics (edit tools/top_tunes.txt), the same way
top-tunes:
	python3 tools/random_tunes.py --list tools/top_tunes.txt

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

build-host/install_test: test/install_test.c src/system/install.c src/system/install.h src/system/fetch.h src/system/crc32.c ../common/boot/boot.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/boot -o $@ test/install_test.c src/system/install.c src/system/crc32.c

build-host/menu_test: test/menu_test.c src/scenes/dac_menu.c src/scenes/clock_menu.c src/scenes/help.c src/scenes/help.h src/scenes/menu.c src/output/brightness.c src/scenes/menu.h src/system/roms.h src/system/shelf.c src/system/shelf.h ../common/boot/programs.h
	@mkdir -p build-host
	cc $(CFLAGS) -I../common/snes -I../common/boot -o $@ test/menu_test.c src/scenes/clock_menu.c src/scenes/help.c src/scenes/menu.c src/system/shelf.c -DSID_BUS_PARALLEL src/output/brightness.c $(wildcard ../common/scope/*.c) -lm

# WEATHER on a simulated fetch
build-host/weather_test: test/weather_test.c test/svg.h src/scenes/weather_scene.c src/scenes/weather_scene.h src/system/mode.h src/system/fetch.h ../common/scope/weather.c ../common/scope/dlist.c ../common/scope/scope.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Itest/fake $(filter -I%,$(CFLAGS)) -o $@ test/weather_test.c src/scenes/weather_scene.c ../common/scope/weather.c ../common/scope/dlist.c -lm

build-host/brightness_test: test/brightness_test.c src/output/brightness.c src/output/brightness.h src/scenes/menu.c src/scenes/menu.h test/fake/hardware/i2c.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wno-gnu -Itest/fake $(filter -I%,$(CFLAGS)) -I../common/snes -I../common/boot -o $@ test/brightness_test.c src/output/brightness.c src/scenes/menu.c $(wildcard ../common/scope/*.c) -lm

build-host/encoder_test: test/encoder_test.c src/system/encoder.c src/system/encoder.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -Wall -Wextra -Werror -Itest/encoder_sdk -Isrc/system -o $@ test/encoder_test.c

build-host/stations_test: test/stations_test.c src/sound/stations.c src/sound/stations.h
	@mkdir -p build-host
	cc -std=gnu11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra $(filter -I%,$(CFLAGS)) -o $@ test/stations_test.c src/sound/stations.c

preview: build-host/preview build-host/weather_test
	build-host/preview
	for n in 1 2 3; do rsvg-convert build-host/menu-$$n.svg -o build-host/menu-$$n.png; done
	cp build-host/menu-2.png docs/menu.png
	cp build-host/menu-3.png docs/menu-settings.png
	rsvg-convert build-host/menu-own.svg -o docs/menu-own.png
	rsvg-convert build-host/menu-clock.svg -o docs/menu-clock.png
	rsvg-convert build-host/cal.svg -o docs/cal.png
	rsvg-convert build-host/strokes.svg -o docs/strokes.png
	rsvg-convert build-host/snes.svg -o docs/snes-tunes.png
	build-host/weather_test
	rsvg-convert build-host/weather.svg -o docs/weather.png
	rsvg-convert build-host/weather-icons.svg -o docs/weather-icons.png

build-host/preview: test/preview.c test/svg.h src/scenes/volume.c src/scenes/volume.h src/scenes/clock_menu.c src/scenes/help.c src/scenes/help.h src/scenes/menu.c src/output/brightness.c src/scenes/menu.h src/output/calib.c src/output/calib.h src/output/strokes.c src/output/strokes.h src/output/spirals.c src/output/spirals.h src/output/stream.c $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc $(CFLAGS) -I../common/snes -I../common/boot -o $@ test/preview.c src/scenes/volume.c src/scenes/menu.c src/scenes/help.c src/scenes/clock_menu.c -DSID_BUS_PARALLEL src/output/brightness.c src/output/calib.c src/output/strokes.c src/output/spirals.c src/output/stream.c $(wildcard ../common/scope/*.c) -lm

clean:
	rm -rf build-host build build-sidkick

.PHONY: sidkick-stills fill-stills serve stick ard zdf play check build flash sidkick flash-sidkick size comics giana bubble frogger boulder thrust clip random-tunes hvsc top-tunes monitor viewer preview clean snes-still mod-still xm-same
