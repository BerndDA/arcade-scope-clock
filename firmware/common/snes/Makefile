# The SNES for games drawn anew
#   make check    our processors against LakeSnes': each instruction with random numbers, then the game instruction by
#                 instruction, then the whole console beside it (the game and the emulator: make get in
#                 simulator/tools/mario-kart)
#   make gen      w65ops.h and spcops.h from gen65.py and genspc.py
ROOT = $(abspath ../../..)
TOOL = $(ROOT)/simulator/tools/mario-kart
GAME = $(ROOT)/build/snes
LAKE = $(GAME)/lakesnes/snes
ROM = $(GAME)/Super Mario Kart (USA).sfc
B = build
CC = cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -isystem $(LAKE) -I $(TOOL)
OURS = w65.c spc.c
HEAD = $(wildcard *.h test/*.h)
# (wrapped where they are defined; who calls them gets ours)
ONLY_cpu = -Dcpu_runOpcode=lake_cpu_runOpcode
ONLY_spc = -Dspc_runOpcode=lake_spc_runOpcode
ONLY_cart = -Dcart_read=lake_cart_read -Dcart_write=lake_cart_write
ONLY_dsp = -Ddsp_write=lake_dsp_write -Ddsp_cycle=lake_dsp_cycle
NAMES = $(basename $(notdir $(wildcard $(LAKE)/*.c)))

check: $(B)/check $(B)/whole $(B)/theirs.bin
	@$(MAKE) --no-print-directory -j5 fuzz game1 game2 game3 whole
fuzz:
	@$(B)/check fuzz 1000
game1 game2 game3: game%:
	@$(B)/check "$(ROM)" $$(($* * 1000 - 999)) $$(($* * 1000)) | grep -v -e Loaded -e MARIO -e banks
whole:
	@$(B)/whole "$(ROM)" $(B)/theirs.bin 3000
theirs: $(B)/theirs.bin
gen:
	python3 gen65.py > w65ops.h
	python3 genspc.py > spcops.h

$(B)/%.o: $(LAKE)/%.c Makefile
	@mkdir -p $(B)
	@cc -O2 -w $(ONLY_$*) -c $< -o $@
$(B)/dsp1.o: $(TOOL)/dsp1.cpp $(TOOL)/smk.h
	@mkdir -p $(B)
	@c++ -std=c++11 -O2 -w -I $(GAME)/dsp1 -I $(TOOL) -c $< -o $@
THEIRS = $(NAMES:%=$(B)/%.o) $(B)/dsp1.o
$(B)/check: test/check.c $(OURS) $(HEAD) $(THEIRS)
	$(CC) test/check.c $(OURS) $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $@
$(B)/whole: test/whole.c console.c $(OURS) $(HEAD) $(B)/dsp1.o
	$(CC) test/whole.c console.c $(OURS) $(B)/dsp1.o -lc++ -lm -o $@
$(B)/theirs.bin: test/whole_lake.c test/plain.c test/game.h $(THEIRS)
	$(CC) test/whole_lake.c test/plain.c $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $(B)/whole_lake
	$(B)/whole_lake "$(ROM)" 3000 $@ > /dev/null

.PHONY: check fuzz game1 game2 game3 whole theirs gen
