# Super Mario Kart on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_kart.uf2, the game; build/kart_measure.uf2, its processors alone (the ROM is in both: never in the repo)
#   make check     on the Mac: the scenes' strokes drawn from our console, stills in build/kart/stills; its sound's notes beside LakeSnes'
#   make flash     the game into its place beside the clock (../boot), and start it; the clock and the best times stay
#                  (are there none: those from build/kart/times.bin)
#   make times     the best times to build/kart/times.bin in the repo's root
#   make flash-measure, make measure   the processors alone: times over USB, the checksums compared with the Mac's
#   make flash PROFILE=1   with src/profile.c: where a picture's time goes
#   make flash SOUND=SNES  its own sound, for a SIDKick with the firmware of ../sidkick; kept in the build folder, SOUND=SID goes back
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make viewer-check   what that page gets: whole packets, the SID's writes the Mac's
ROOT = $(abspath ../..)
SNES = ../common/snes
TOOL = $(ROOT)/simulator/tools/mario-kart
GAME = $(ROOT)/build/snes
ROM = $(GAME)/Super Mario Kart (USA).sfc
# The best times (src/saves.c), a copy
TIMES = $(ROOT)/build/kart/times.bin
TIMES_AT = 0x103F8000
times = @$(PICO) picotool save -r $(TIMES_AT) 0x103FC000 $(TIMES).$(1) -t bin -F $(CLOCK) > /dev/null
H = build-host
PROFILE = 0
SOUND ?=
PICO = . ../controller/env.sh &&
# The clock's own number: the SIDKick on USB is a Pico, too
CLOCK = --ser 46B26BC426FFEDA9

build: $(H)/kart.sfc $(H)/ipl.bin $(H)/tracks.bin
	$(PICO) cmake -S . -B build -DPROFILE=$(PROFILE) $(if $(SOUND),-DSOUND=$(SOUND)) > /dev/null && ninja -C build
$(H)/kart.sfc:
	@mkdir -p $(H)
	cp "$(ROM)" $@
$(H)/ipl.bin: $(H)/kart.sfc
	$(MAKE) -C $(SNES) theirs
	head -c 64 $(SNES)/build/theirs.bin > $@
$(H)/dsp1.o: $(TOOL)/dsp1.cpp
	@mkdir -p $(H)
	c++ -std=c++11 -O2 -w -I $(GAME)/dsp1 -I $(TOOL) -c $< -o $@
HOST = cc -std=gnu11 -O2 -Wall -Wextra -Wdouble-promotion -DSMK_LINES=300 -DSMK_VERTS=1800 -I $(SNES) -I $(SNES)/test -I $(TOOL) -I ../common/scope -I src
CONSOLE = $(SNES)/console.c $(SNES)/w65.c $(SNES)/spc.c $(TOOL)/smklines.c $(TOOL)/smkdrivers.c
$(H)/tracks: tools/tracks.c $(CONSOLE) $(H)/dsp1.o $(wildcard $(SNES)/*.h $(TOOL)/*.h src/*.h)
	$(HOST) tools/tracks.c $(CONSOLE) $(H)/dsp1.o -lc++ -lm -o $@
$(H)/tracks.bin: $(H)/tracks $(H)/kart.sfc $(H)/ipl.bin
	$(H)/tracks $(H)/kart.sfc $(H)/ipl.bin $@
$(H)/scene: test/scene.c src/scene.c $(CONSOLE) $(TOOL)/smkmenus.c $(H)/dsp1.o $(wildcard $(SNES)/*.h $(TOOL)/*.h src/*.h)
	$(HOST) test/scene.c src/scene.c $(CONSOLE) $(TOOL)/smkmenus.c ../common/scope/dlist.c $(H)/dsp1.o -lc++ -lm -o $@
$(H)/sound: test/sound.c src/sound.c $(CONSOLE) $(SNES)/sdsp.c $(TOOL)/smksid.c $(H)/dsp1.o $(wildcard $(SNES)/*.h $(TOOL)/*.h src/*.h)
	$(HOST) test/sound.c src/sound.c $(CONSOLE) $(SNES)/sdsp.c $(TOOL)/smksid.c $(H)/dsp1.o -lc++ -lm -o $@
$(H)/saves: test/saves.c src/saves.c src/saves.h $(wildcard test/fake/*/*.h)
	@mkdir -p $(H)
	cc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I test/fake test/saves.c -o $@
check: $(H)/scene $(H)/sound $(H)/tracks.bin $(H)/saves
	$(H)/saves $(H)/times.bin
	python3 tools/times.py $(H)/times.bin $(H)/times.sram && cmp $(H)/times.sram $(H)/times.bin.sram
	node tools/sound.js
	node tools/stills.js
	node tools/alltracks.js
$(H)/run: $(wildcard $(SNES)/*.[ch] $(SNES)/test/*.[ch]) $(H)/dsp1.o
	cc -std=gnu11 -O2 -Wall -Wextra -I $(TOOL) $(SNES)/test/run.c $(SNES)/console.c $(SNES)/w65.c $(SNES)/spc.c $(H)/dsp1.o -lc++ -o $@

times:
	$(call times,now)
	@if python3 tools/times.py $(TIMES).now; then mv $(TIMES).now $(TIMES); else rm -f $(TIMES).now; echo "no best times on the clock"; fi
	$(PICO) picotool reboot $(CLOCK)
flash: build
	$(call times,now)
	@if ! python3 tools/times.py $(TIMES).now && [ -f $(TIMES) ]; then $(PICO) picotool load $(TIMES) -t bin -o $(TIMES_AT) --ignore-partitions -v $(CLOCK); fi
	@rm -f $(TIMES).now
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/scope_kart.bin
	python3 tools/start.py
flash-measure: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/kart_measure.bin
	python3 tools/start.py
viewer:
	$(MAKE) -C ../controller viewer
viewer-check: $(H)/sound
	$(H)/sound $(H)/kart.sfc $(H)/ipl.bin 1200 1 $(H)/on
	python3 tools/viewer.py 15 $(H)/on.sid
measure: $(H)/run $(H)/ipl.bin
	python3 tools/measure.py $(H)/run $(H)/kart.sfc $(H)/ipl.bin
.PHONY: build check viewer viewer-check flash-measure flash measure times
