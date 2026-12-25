# Super Mario World on the clock's Pico 2 W, a firmware of its own: README.md
#   make check     on the Mac: the scenes' strokes drawn from our console, on one sheet: build/marioworld/stills/all.png; the
#                  processors as split for the Pico
#   make build     build/scope_mworld.uf2 (the ROM is in it: never in the repo)
#   make flash     the game into Kart's place beside the clock (../boot), and start it; and a copy for the clock's server
#   make image     only that copy: MARIO WORLD in the clock's menu loads it
#   make measure   the tests' run on the Pico: its checksums beside the Mac's, its times
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make hot       hot65.txt, hotspc.txt anew: which instructions the game uses often
SHELL = /bin/bash
ROOT = $(abspath ../..)
SNES = ../common/snes
TOOL = $(ROOT)/simulator/tools/mario-world
ROM = $(ROOT)/build/snes/Super Mario World (USA).sfc
H = build-host
PICO = . ../controller/env.sh &&

# The console for this game: its cartridge, the slow ROM; the drawing as on the Pico
KIND = -DCON_LOROM -DW65_FETCH=8
HOST = cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion $(KIND) -I $(SNES) -I $(SNES)/test -I $(TOOL) -I ../common/scope -I src -I test
CONSOLE = $(H)/console.o $(H)/w65.o $(H)/spc.o
STROKES = $(TOOL)/smwlines.c $(TOOL)/smwdraw.c $(TOOL)/smwhero.c $(TOOL)/smwmenus.c ../common/scope/dlist.c
AS_THERE = -DPIECES=6 -DSMW_SHAPES=600 -DSMW_FAR_FILE_ONLY -DSMW_LATER=later -DSMW_ROWS=72
HEAD = $(wildcard $(SNES)/*.h $(TOOL)/*.h src/*.h test/*.h)

build: $(H)/smw.sfc $(H)/ipl.bin $(H)/far.bin $(H)/smw65hot.h
	$(PICO) cmake -S . -B build > /dev/null && ninja -C build
$(H)/smw.sfc:
	@mkdir -p $(H)
	cp "$(ROM)" $@
$(H)/smw65hot.h: hot65.txt hotspc.txt $(SNES)/gen65.py $(SNES)/genspc.py
	@mkdir -p $(H)
	python3 $(SNES)/genspc.py hotspc.txt > $(H)/smwspchot.h
	python3 $(SNES)/gen65.py hot65.txt > $@
$(H)/%.o: $(SNES)/%.c $(HEAD)
	@mkdir -p $(H)
	$(HOST) -c $< -o $@
$(H)/far: tools/far.c $(CONSOLE) $(STROKES) $(HEAD)
	$(HOST) tools/far.c $(CONSOLE) $(STROKES) -lm -o $@
$(H)/far.bin: $(H)/far $(H)/smw.sfc
	$(H)/far $(H)/smw.sfc $@
$(H)/scene: test/scene.c src/scene.c $(CONSOLE) $(STROKES) $(HEAD)
	$(HOST) $(AS_THERE) test/scene.c src/scene.c $(CONSOLE) $(STROKES) -lm -o $@
$(H)/count: test/count.c $(CONSOLE) $(HEAD)
	$(HOST) -DW65_COUNT -DSPC_COUNT test/count.c $(SNES)/console.c $(SNES)/w65.c $(SNES)/spc.c -o $@
$(H)/ipl.bin: $(SNES)/ipl.h
	@mkdir -p $(H)
	printf '#include <stdio.h>\n#include "ipl.h"\nint main(void) { return fwrite(con_own_ipl, 1, 64, stdout) != 64; }\n' > $(H)/ipl.c
	cc -I $(SNES) $(H)/ipl.c -o $(H)/ipl && $(H)/ipl > $@
hot: $(H)/count $(H)/smw.sfc
	node $(SNES)/hot.js $(H)/count $(H)/smw.sfc - tools/runs.js .
# The tests' run: undivided, and as on the Pico (w65.c), with the same checksums
$(H)/run: test/run.c $(CONSOLE) $(HEAD)
	$(HOST) test/run.c $(CONSOLE) -o $@
SPLIT = $(HOST) -DW65_HOT_H='"$(CURDIR)/$(H)/smw65hot.h"' -DSPC_HOT_H='"$(CURDIR)/$(H)/smwspchot.h"'
$(H)/%hot.o: $(SNES)/%.c $(H)/smw65hot.h $(HEAD)
	$(SPLIT) -DW65_HOT -DSPC_HOT -c $< -o $@
$(H)/%step.o: $(SNES)/%.c $(H)/smw65hot.h $(HEAD)
	$(SPLIT) -DW65_STEP -DSPC_STEP -c $< -o $@
PARTS = $(H)/console.o $(H)/w65hot.o $(H)/w65step.o $(H)/spchot.o $(H)/spcstep.o
$(H)/run_hot: test/run.c $(PARTS)
	$(HOST) test/run.c $(PARTS) -o $@
split: $(H)/run $(H)/run_hot $(H)/smw.sfc
	@cmp <($(H)/run $(H)/smw.sfc) <($(H)/run_hot $(H)/smw.sfc) && echo "as on the Pico: 17 checksums the same"
stills: $(H)/scene $(H)/far.bin
	@node tools/stills.js
check:
	@$(MAKE) --no-print-directory -j6 split stills

image: build
	@mkdir -p $(ROOT)/server/firmware
	cp build/scope_mworld.bin $(ROOT)/server/firmware/mworld.bin.new && mv $(ROOT)/server/firmware/mworld.bin.new $(ROOT)/server/firmware/mworld.bin
	python3 ../controller/tools/serve.py --write > /dev/null
flash: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/scope_mworld.bin
	python3 ../kart/tools/start.py mworld
measure: $(H)/run
	python3 tools/measure.py $(H)/run $(H)/smw.sfc
viewer:
	$(MAKE) -C ../controller viewer
.PHONY: build image hot check split stills flash measure viewer
