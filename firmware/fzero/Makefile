# F-Zero on the clock's Pico 2 W, a firmware of its own: README.md
#   make check     on the Mac: the scenes' strokes drawn from our console, on one sheet: build/fzero/stills/all.png; the
#                  races of all courses beside LakeSnes'
#   make build     build/scope_fzero.uf2, the game; build/fzero_measure.uf2, its processors alone (the ROM is in both: never in the repo)
#   make flash     the game into Kart's place beside the clock (../boot), and start it; and a copy for the clock's server
#   make image     only that copy: F-ZERO in the clock's menu loads it
#   make flash-measure, make measure   the processors alone: times over USB, the checksums compared with the Mac's
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make hot       hot65.txt, hotspc.txt anew: which instructions the game uses often
SHELL = /bin/bash
ROOT = $(abspath ../..)
SNES = ../common/snes
TOOL = $(ROOT)/simulator/tools/f-zero
GAME = $(ROOT)/build/snes
LAKE = $(GAME)/lakesnes/snes
ROM = $(firstword $(wildcard $(GAME)/F-Zero*.sfc) $(GAME)/f-zero_202501/F-Zero (USA).sfc)
H = build-host
PICO = . ../controller/env.sh &&
# Into a Grand Prix' first race (scenes.js)
WAY = $(shell node -p 'require("$(TOOL)/scenes.js").GP.join(" ")')

# The console for this game: its cartridge, the slow ROM
KIND = -DCON_LOROM -DW65_FETCH=8 -DFZ_LINES=300 -DFZ_VERTS=1800
HOST = cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion $(KIND) -I $(SNES) -I $(TOOL) -I ../common/scope -I src -I test
# (one by one: the processors take the compiler half a minute)
CONSOLE = $(H)/console.o $(H)/w65.o $(H)/spc.o
STROKES = $(TOOL)/fzlines.c $(TOOL)/fzmenus.c ../common/scope/dlist.c
HEAD = $(wildcard $(SNES)/*.h $(TOOL)/*.h src/*.h test/*.h)

build: $(H)/fzero.sfc $(H)/ipl.bin $(H)/tracks.bin $(H)/fz65hot.h
	$(PICO) cmake -S . -B build > /dev/null && ninja -C build
$(H)/fzero.sfc:
	@mkdir -p $(H)
	cp "$(ROM)" $@
$(H)/fz65hot.h: hot65.txt hotspc.txt $(SNES)/gen65.py $(SNES)/genspc.py
	@mkdir -p $(H)
	python3 $(SNES)/genspc.py hotspc.txt > $(H)/fzspchot.h
	python3 $(SNES)/gen65.py hot65.txt > $@
$(H)/%.o: $(SNES)/%.c $(HEAD)
	@mkdir -p $(H)
	$(HOST) -c $< -o $@
$(H)/tracks: tools/tracks.c $(CONSOLE) $(STROKES) $(HEAD)
	@mkdir -p $(H)
	$(HOST) tools/tracks.c $(CONSOLE) $(TOOL)/fzlines.c -lm -o $@
$(H)/tracks.bin: $(H)/tracks $(H)/fzero.sfc
	$(H)/tracks $(H)/fzero.sfc $@ $(WAY)
$(H)/scene: test/scene.c src/scene.c $(CONSOLE) $(STROKES) $(HEAD)
	@mkdir -p $(H)
	$(HOST) test/scene.c src/scene.c $(CONSOLE) $(STROKES) -lm -o $@
$(H)/count: $(SNES)/test/count.c $(CONSOLE) $(HEAD)
	@mkdir -p $(H)
	$(HOST) -DW65_COUNT -DSPC_COUNT $(SNES)/test/count.c $(CONSOLE) -o $@
# (test/count.c wants the boot ROM as a file)
$(H)/ipl.bin: $(SNES)/ipl.h
	@mkdir -p $(H)
	printf '#include <stdio.h>\n#include "ipl.h"\nint main(void) { return fwrite(con_own_ipl, 1, 64, stdout) != 64; }\n' > $(H)/ipl.c
	cc -I $(SNES) $(H)/ipl.c -o $(H)/ipl && $(H)/ipl > $@
hot: $(H)/count $(H)/ipl.bin $(H)/fzero.sfc
	node $(SNES)/hot.js $(H)/count $(H)/fzero.sfc $(H)/ipl.bin $(TOOL)/scenes.js .
# The measurement's run: undivided, and as on the Pico (w65.c), with the same checksums
$(H)/run: test/run.c $(CONSOLE) $(HEAD)
	$(HOST) -I $(SNES)/test test/run.c $(CONSOLE) -o $@
SPLIT = $(HOST) -DW65_HOT_H='"$(CURDIR)/$(H)/fz65hot.h"' -DSPC_HOT_H='"$(CURDIR)/$(H)/fzspchot.h"'
$(H)/%hot.o: $(SNES)/%.c $(H)/fz65hot.h $(HEAD)
	$(SPLIT) -DW65_HOT -DSPC_HOT -c $< -o $@
$(H)/%step.o: $(SNES)/%.c $(H)/fz65hot.h $(HEAD)
	$(SPLIT) -DW65_STEP -DSPC_STEP -c $< -o $@
PARTS = $(H)/console.o $(H)/w65hot.o $(H)/w65step.o $(H)/spchot.o $(H)/spcstep.o
$(H)/run_hot: test/run.c $(PARTS)
	$(HOST) -I $(SNES)/test test/run.c $(PARTS) -o $@
split: $(H)/run $(H)/run_hot $(H)/fzero.sfc $(H)/ipl.bin
	@cmp <($(H)/run $(H)/fzero.sfc $(H)/ipl.bin 3000) <($(H)/run_hot $(H)/fzero.sfc $(H)/ipl.bin 3000) && echo "as on the Pico: 30 checksums the same"
stills: $(H)/scene $(H)/tracks.bin
	@node tools/stills.js
check:
	@$(MAKE) --no-print-directory -j6 split stills

image: build
	@mkdir -p $(ROOT)/server/firmware
	cp build/scope_fzero.bin $(ROOT)/server/firmware/fzero.bin.new && mv $(ROOT)/server/firmware/fzero.bin.new $(ROOT)/server/firmware/fzero.bin
	python3 ../controller/tools/serve.py --write > /dev/null
flash: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/scope_fzero.bin
	python3 ../kart/tools/start.py fzero
flash-measure: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/fzero_measure.bin
	python3 ../kart/tools/start.py fzero
measure: $(H)/run $(H)/ipl.bin
	PRODUCT="Arcade Scope F-Zero" python3 ../kart/tools/measure.py $(H)/run $(H)/fzero.sfc $(H)/ipl.bin
viewer:
	$(MAKE) -C ../controller viewer
.PHONY: build image hot check split stills flash flash-measure measure viewer
