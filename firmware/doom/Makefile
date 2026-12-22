# Doom on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_doom.uf2 (Pico SDK from ../controller/env.sh; Doom's source and WAD from make get in
#                  ../../simulator/tools/doom)
#   make check     on the Mac: the lean engine's strokes are the original's, over the game's three demos
#   make backup    the clock's whole flash (firmware, settings, pairing, files) to build/doom/clock.bin in the
#                  repo's root, checked against the clock. Not in git: it has the Wi-Fi password. An existing one is
#                  kept: move it away for a new one
#   make flash     Doom instead of the clock's firmware and files (needs the backup)
#   make measure   its numbers over USB, beside the Mac's checksums
#   make restore   the clock as it was, from the backup
DOOM = $(abspath ../../build/doom)
SRC = $(DOOM)/doomgeneric/doomgeneric
SIM = ../../simulator/tools/doom
BACKUP = $(DOOM)/clock.bin
WAD = $(DOOM)/wad/doom1.wad
CUT = $(DOOM)/wad/cut.bin
WAD_AT = 0x10080000
ZONE_KB ?= 380
PICO = . ../controller/env.sh &&
H = build-host

build:
	$(PICO) cmake -S . -B build -DZONE_KB=$(ZONE_KB) > /dev/null && ninja -C build

$(CUT): $(WAD) tools/cutwad.py
	python3 tools/cutwad.py $(WAD) $(CUT)

backup:
	@if [ -f $(BACKUP) ]; then echo "$(BACKUP) is there already: kept"; else \
	$(PICO) umask 077 && picotool save -a $(BACKUP).new -t bin -f && sleep 4 && \
	picotool verify $(BACKUP).new -t bin -o 0x10000000 -f && mv $(BACKUP).new $(BACKUP); fi

flash: build $(CUT)
	@[ -f $(BACKUP) ] || { echo "make backup first: this writes over the clock's firmware and files"; exit 1; }
	$(PICO) picotool load $(CUT) -t bin -o $(WAD_AT) -v -F && picotool load build/scope_doom.uf2 -v -x

restore:
	@[ -f $(BACKUP) ] || { echo "no $(BACKUP)"; exit 1; }
	$(PICO) picotool load $(BACKUP) -t bin -o 0x10000000 -v -F && picotool reboot

measure: $(H)/measure_host $(CUT)
	python3 tools/measure.py $(H)/measure_host $(CUT)

# The lean engine on the Mac
NAMES = $(shell cat engine.txt)
FLAGS = -O2 -DNORMALUNIX -D_DEFAULT_SOURCE -DLITE_HOST
OURS = -std=gnu99 -Wall -Wextra -Wno-unused-parameter -isystem $(SRC) -I engine -I src -I $(SIM) -I ../common/scope
$(H)/%.o: $(SRC)/%.c
	@mkdir -p $(H)
	cc $(FLAGS) -w $(if $(filter r_main,$*),-DR_DrawMasked=R_DrawNothing) $(if $(filter d_iwad,$*),-DM_FileExists=lite_file_exists) -c $< -o $@

$(H)/lite_host: $(patsubst %,$(H)/%.o,$(filter-out am_map,$(NAMES))) $(wildcard engine/*.c engine/*.h) test/lite_host.c $(wildcard $(SIM)/*.c $(SIM)/*.h)
	cc $(FLAGS) $(OURS) $(filter %.o,$^) engine/*.c test/lite_host.c $(addprefix $(SIM)/,doom_host.c doomlines.c doommap.c doomscreen.c doomtext.c) -lm -o $@

$(H)/measure_host: $(patsubst %,$(H)/%.o,$(NAMES)) $(wildcard engine/*.c engine/*.h) test/measure_host.c src/measure.c src/measure.h
	cc $(FLAGS) $(OURS) $(filter %.o,$^) engine/*.c test/measure_host.c src/measure.c -lm -o $@

# (the original crashes at a demo's end, in its own I_Quit: compare.py wants enough frames instead)
check: $(H)/lite_host $(CUT)
	@node -e "require('$(abspath $(SIM))/build.js').build('doom_host', ['doom_host.c'])"
	@$(MAKE) --no-print-directory -j3 check1 check2 check3

check1 check2 check3: check%:
	@mkdir -p $(H)/demo$*
	-@cd $(H)/demo$* && $(DOOM)/obj/doom_host original all -- -iwad $(WAD) -config x.cfg -playdemo demo$* > original.log 2>&1
	@cd $(H)/demo$* && LITE_WAD=$(CUT) ../lite_host lean all -- -iwad doom1.wad -playdemo demo$* > lean.log
	@printf 'demo $*: '; python3 test/compare.py $(H)/demo$*/original $(H)/demo$*/lean

.PHONY: build backup flash restore measure check check1 check2 check3
