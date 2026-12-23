# Doom on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_doom.uf2 (Pico SDK from ../controller/env.sh; Doom's source and WAD from make get in
#                  ../../simulator/tools/doom)
#   make check     on the Mac: the lean engine's strokes are the original's, over the game's three demos
#   make backup    the clock's whole flash (firmware, settings, pairing, files) to build/doom/clock.bin in the
#                  repo's root, checked against the clock. Not in git: it has the Wi-Fi password. An existing one is
#                  kept: move it away for a new one
#   make flash     Doom instead of the clock's firmware and files (needs the backup)
#   make measure   its numbers over USB, beside the Mac's checksums; WIDE=1: with the picture for a scope
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make film      a film of it (build/doom/film/doom.mp4), rendered on the Mac; WIDE=1: as on a scope
#   make song SONG=E1M1 LENGTH=100   a song as a WAV (build/doom/music), as the Pico plays it
#   make restore   the clock as it was, from the backup
DOOM = $(abspath ../../build/doom)
SRC = $(DOOM)/doomgeneric/doomgeneric
SIM = ../../simulator/tools/doom
BACKUP = $(DOOM)/clock.bin
WAD = $(DOOM)/wad/doom1.wad
CUT = $(DOOM)/wad/cut.bin
FLASH = $(DOOM)/wad/flash.bin
WAD_OFFSET = 0xDA000
WAD_AT = 0x100DA000
ZONE_KB ?= 148
PICO = . ../controller/env.sh &&
H = build-host

build:
	$(PICO) cmake -S . -B build -DZONE_KB=$(ZONE_KB) -DWAD_OFFSET=$(WAD_OFFSET) > /dev/null && ninja -C build

$(CUT): $(WAD) tools/cutwad.py
	python3 tools/cutwad.py $(WAD) $(CUT)

backup:
	@if [ -f $(BACKUP) ]; then echo "$(BACKUP) is there already: kept"; else \
	$(PICO) umask 077 && picotool save -a $(BACKUP).new -t bin -f && sleep 4 && \
	picotool verify $(BACKUP).new -t bin -o 0x10000000 -f && mv $(BACKUP).new $(BACKUP); fi

# The WAD for the flash points into the firmware's lite_pool: made anew after each build
wad: build $(H)/packed.bin
	@$(PICO) set -- $$(arm-none-eabi-nm -S build/scope_doom.elf | awk '$$4 == "lite_pool" { print "0x" $$1, "0x" $$2 }') && \
	python3 tools/cutwad.py $(WAD) $(FLASH) $(H)/packed.bin $(WAD_AT) $$1 $$2 && \
	{ [ $$(stat -f %z build/scope_doom.bin) -le $$(($(WAD_OFFSET))) ] || { echo "the firmware reaches into the WAD: WAD_OFFSET"; exit 1; }; } && \
	[ $$(($(WAD_OFFSET) + $$(stat -f %z $(FLASH)))) -le $$((0x3fc000)) ] || { echo "too large for the flash: the clock's settings begin at 0x3FC000"; exit 1; }

flash: wad
	@[ -f $(BACKUP) ] || { echo "make backup first: this writes over the clock's firmware and files"; exit 1; }
	$(PICO) picotool load $(FLASH) -t bin -o $(WAD_AT) --ignore-partitions -u -v -F && picotool load build/scope_doom.uf2 --ignore-partitions -u -v -x

restore:
	@[ -f $(BACKUP) ] || { echo "no $(BACKUP)"; exit 1; }
	$(PICO) picotool load $(BACKUP) -t bin -o 0x10000000 --ignore-partitions -u -v -F && picotool reboot

viewer:
	$(MAKE) -C ../controller viewer

measure: $(H)/measure_host $(CUT)
	python3 tools/measure.py $(H)/measure_host $(CUT) $(if $(WIDE),wide)

# The lean engine on the Mac
NAMES = $(shell cat engine.txt)
FLAGS = -O2 -DNORMALUNIX -D_DEFAULT_SOURCE -DLITE_HOST
LINES = $(addprefix $(SIM)/,doomlines.c doomtrace.c doomscreen.c doomtext.c) $(H)/doommap.o
OURS = -std=gnu99 -Wall -Wextra -Wno-unused-parameter -isystem $(SRC) -I $(H) -I engine -I src -I $(SIM) -I ../common/scope
# (r_main.c without its tables: engine/lite_render.c)
R_MAIN = -DR_DrawMasked=R_DrawNothing $(foreach n,R_Init R_ExecuteSetViewSize viewangletox xtoviewangle scalelight zlight,-D$(n)=dropped_$(n))
$(H)/angles.h: tools/angles.py
	@mkdir -p $(H)
	python3 tools/angles.py $(SRC)/tables.c $@
$(H)/%.o: $(SRC)/%.c Makefile
	@mkdir -p $(H)
	cc $(FLAGS) -w $(if $(filter r_main,$*),$(R_MAIN)) $(if $(filter d_iwad,$*),-DM_FileExists=lite_file_exists) $(if $(filter st_stuff,$*),-DZ_Malloc=lite_no_malloc) $(if $(filter f_finale,$*),-DF_Drawer=dropped_F_Drawer) -c $< -o $@

$(H)/doommap.o: $(SIM)/doommap.c $(SIM)/doomlines.h Makefile
	@mkdir -p $(H)
	cc $(FLAGS) -w -DAM_Drawer=dropped_AM_Drawer -I $(SRC) -I $(SIM) -c $< -o $@

$(H)/lite_host: $(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES))) $(H)/angles.h $(wildcard engine/*.c engine/*.h) test/lite_host.c $(wildcard $(SIM)/*.c $(SIM)/*.h) $(H)/doommap.o
	cc $(FLAGS) $(OURS) $(filter-out $(H)/doommap.o,$(filter %.o,$^)) engine/*.c test/lite_host.c $(SIM)/doom_host.c $(LINES) -lm -o $@

$(H)/measure_host: $(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES))) $(H)/angles.h $(wildcard engine/*.c engine/*.h) test/measure_host.c src/measure.c src/measure.h $(LINES)
	cc $(FLAGS) $(OURS) $(filter-out $(H)/doommap.o,$(filter %.o,$^)) engine/*.c test/measure_host.c src/measure.c $(LINES) -lm -o $@

$(H)/pack: $(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES))) $(H)/angles.h $(wildcard engine/*.c engine/*.h) tools/pack.c src/measure.c src/measure.h $(LINES)
	cc $(FLAGS) $(OURS) $(filter-out $(H)/doommap.o,$(filter %.o,$^)) engine/*.c tools/pack.c src/measure.c $(LINES) -lm -o $@
$(H)/packed.bin: $(H)/pack $(CUT)
	$(H)/pack $(CUT) $@ > /dev/null

# (the original crashes at a demo's end, in its own I_Quit: compare.py wants enough frames instead)
check: $(H)/lite_host $(CUT)
	@node -e "require('$(abspath $(SIM))/build.js').build('doom_host', ['doom_host.c'])"
	@$(MAKE) --no-print-directory -j4 check1 check2 check3 screens screens_wide demos_wide songs

# (memory checked: the drawing code we dropped would write to address 0)
screens: $(H)/screens_host $(CUT)
	@$(H)/screens_host $(CUT) screens > $(H)/screens.log && tail -1 $(H)/screens.log
screens_wide: $(H)/screens_host $(CUT)
	@DOOMLINES_WIDE=1 $(H)/screens_host $(CUT) screens > $(H)/screens_wide.log && tail -1 $(H)/screens_wide.log
# the demos and levels: nothing outside a scope's screen
demos_wide: $(H)/measure_host $(CUT)
	@DOOMLINES_WIDE=1 $(H)/measure_host $(CUT) > $(H)/demos_wide.log && echo "demos on a scope: nothing outside"
$(H)/screens_host: $(H)/measure_host
	@cc -g -fsanitize=address $(FLAGS) $(OURS) $(filter-out $(H)/doommap.o,$(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES)))) engine/*.c test/measure_host.c src/measure.c $(LINES) -lm -o $@

# A song on the Mac: E1M1 to E1M9, INTER, INTRO, VICTOR
SONG ?= E1M1
LENGTH ?= 100
song: $(H)/song $(H)/sounds.bin
	@mkdir -p $(DOOM)/music
	$(H)/song $(H)/sounds.bin D_$(SONG) $(DOOM)/music/$(SONG).wav $(LENGTH)
$(H)/song: test/song.c engine/lite_music.c engine/lite_music.h
	cc -O2 -Wall -Wextra -Wdouble-promotion -fsanitize=address,undefined -I engine test/song.c engine/lite_music.c -lm -o $@
# every song past its end, in large and in the Pico's small parts: the same
songs: $(H)/song $(H)/sounds.bin
	@$(H)/song $(H)/sounds.bin

# A film of it, rendered on the Mac as on the tube, with the sounds: title, menu, a new game, scenes of the game's demos
film: $(H)/film_host $(H)/sounds.bin
	$(if $(WIDE),DOOMLINES_WIDE=1) node tools/film.js $(H)/film_host $(H)/sounds.bin $(DOOM)/film/doom$(if $(WIDE),-scope).mp4
$(H)/sounds.bin: $(WAD) tools/cutwad.py
	python3 tools/cutwad.py $(WAD) $@ sounds
$(H)/film_host: $(H)/measure_host test/film_host.c
	cc $(FLAGS) $(OURS) $(filter-out $(H)/doommap.o,$(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES)))) engine/*.c test/film_host.c src/measure.c $(LINES) -lm -o $@

check1 check2 check3: check%:
	@mkdir -p $(H)/demo$*
	-@cd $(H)/demo$* && $(DOOM)/obj/doom_host original all -- -iwad $(WAD) -config x.cfg -playdemo demo$* > original.log 2>&1
	@cd $(H)/demo$* && LITE_WAD=$(CUT) ../lite_host lean all -- -iwad doom1.wad -playdemo demo$* > lean.log
	@printf 'demo $*: '; python3 test/compare.py $(H)/demo$*/original $(H)/demo$*/lean

.PHONY: viewer film song songs screens screens_wide demos_wide build wad backup flash restore measure check check1 check2 check3
