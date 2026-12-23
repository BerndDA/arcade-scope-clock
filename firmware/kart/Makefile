# Super Mario Kart on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_kart.uf2, the game; build/kart_measure.uf2, its processors alone (the ROM is in both: never in the repo)
#   make check     on the Mac: the scenes' strokes drawn from our console, stills in build/kart/stills; its sound's notes beside LakeSnes'
#   make backup    the clock's whole flash to build/kart/clock.bin in the repo's root, as in ../doom. Not in git: it
#                  has the Wi-Fi password. An existing one is kept: move it away for a new one
#   make flash     the game instead of the clock's firmware and files (needs the backup); the best times stay
#   make flash-measure, make measure   the processors alone: times over USB, the checksums compared with the Mac's
#   make flash PROFILE=1   with src/profile.c: where a picture's time goes
#   make flash SOUND=SNES  its own sound, for a SIDKick with the firmware of ../sidkick
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make viewer-check   what that page gets: whole packets, the SID's writes the Mac's
#   make restore   the clock as it was, from the backup; the best times to build/kart/times.bin
ROOT = $(abspath ../..)
SNES = ../common/snes
TOOL = $(ROOT)/simulator/tools/mario-kart
GAME = $(ROOT)/build/snes
ROM = $(GAME)/Super Mario Kart (USA).sfc
BACKUP = $(ROOT)/build/kart/clock.bin
# The best times (src/saves.c): `restore` keeps them here, `flash` puts them back if the clock has none
TIMES = $(ROOT)/build/kart/times.bin
TIMES_AT = 0x103F8000
times = @$(PICO) picotool save -r $(TIMES_AT) 0x103FC000 $(TIMES).$(1) -t bin -F $(CLOCK) > /dev/null
H = build-host
PROFILE = 0
SOUND = SID
PICO = . ../controller/env.sh &&
# The clock's own number: the SIDKick on USB is a Pico, too
CLOCK = --ser 46B26BC426FFEDA9

build: $(H)/kart.sfc $(H)/ipl.bin $(H)/tracks.bin
	$(PICO) cmake -S . -B build -DPROFILE=$(PROFILE) -DSOUND=$(SOUND) > /dev/null && ninja -C build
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

backup:
	@mkdir -p $(dir $(BACKUP))
	@if [ -f $(BACKUP) ]; then echo "$(BACKUP) is there already: kept"; else \
	$(PICO) umask 077 && picotool save -a $(BACKUP).new -t bin -F $(CLOCK) && \
	picotool verify $(BACKUP).new -t bin -o 0x10000000 $(CLOCK) && mv $(BACKUP).new $(BACKUP) && picotool reboot $(CLOCK); fi   # (not started in between: Bluetooth writes)
flash: build
	@[ -f $(BACKUP) ] || { echo "make backup first: this writes over the clock's firmware and files"; exit 1; }
	$(call times,now)
	@if ! python3 tools/times.py $(TIMES).now && [ -f $(TIMES) ]; then $(PICO) picotool load $(TIMES) -t bin -o $(TIMES_AT) -v -F $(CLOCK); fi
	@rm -f $(TIMES).now
	$(PICO) picotool load build/scope_kart.uf2 -u -v -x -f $(CLOCK)
flash-measure: build
	@[ -f $(BACKUP) ] || { echo "make backup first: this writes over the clock's firmware and files"; exit 1; }
	$(PICO) picotool load build/kart_measure.uf2 -u -v -x -f $(CLOCK)
viewer:
	$(MAKE) -C ../controller viewer
viewer-check: $(H)/sound
	$(H)/sound $(H)/kart.sfc $(H)/ipl.bin 1200 1 $(H)/on
	python3 tools/viewer.py 15 $(H)/on.sid
measure: $(H)/run $(H)/ipl.bin
	python3 tools/measure.py $(H)/run $(H)/kart.sfc $(H)/ipl.bin
restore:
	@[ -f $(BACKUP) ] || { echo "no $(BACKUP)"; exit 1; }
	$(call times,now)
	@if python3 tools/times.py $(TIMES).now; then mv $(TIMES).now $(TIMES); else rm -f $(TIMES).now; fi
	$(PICO) picotool load $(BACKUP) -t bin -o 0x10000000 -u -v -F $(CLOCK) && picotool reboot $(CLOCK)


.PHONY: build check viewer viewer-check flash-measure backup flash measure restore
