# The SNES for games drawn anew
#   make check    our processors against LakeSnes': each instruction with random numbers, then the game instruction by
#                 instruction, then the whole console beside it (the game and the emulator: make get in
#                 simulator/tools/mario-kart)
#   make gen      w65ops.h and spcops.h from gen65.py and genspc.py, and the often used ones of them (hot65.txt, hotspc.txt)
#   make hot      hot65.txt and hotspc.txt anew: which instructions the game uses often (hot.js), then make gen
SHELL = /bin/bash
ROOT = $(abspath ../../..)
TOOL = $(ROOT)/simulator/tools/mario-kart
GAME = $(ROOT)/build/snes
LAKE = $(GAME)/lakesnes/snes
SPC = $(ROOT)/build/spc
ALBUM = $(ROOT)/firmware/controller/tools/spc_album.py
ROM = $(GAME)/Super Mario Kart (USA).sfc
B = build
CC = cc -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -isystem $(LAKE) -I $(TOOL)
# as on the Pico: the often used instructions, and the others a second time (w65.c)
OURS = $(B)/w65hot.o $(B)/w65step.o $(B)/spchot.o $(B)/spcstep.o
HEAD = $(wildcard *.h test/*.h)
# (wrapped where they are defined; who calls them gets ours)
ONLY_cpu = -Dcpu_runOpcode=lake_cpu_runOpcode
ONLY_spc = -Dspc_runOpcode=lake_spc_runOpcode
ONLY_cart = -Dcart_read=lake_cart_read -Dcart_write=lake_cart_write
ONLY_dsp = -Ddsp_write=lake_dsp_write -Ddsp_cycle=lake_dsp_cycle
NAMES = $(basename $(notdir $(wildcard $(LAKE)/*.c)))

check: $(B)/check $(B)/check_one $(B)/whole $(B)/sound $(B)/wave $(B)/link $(B)/stune $(B)/theirs.bin
	@$(MAKE) --no-print-directory -j10 fuzz fuzz_one game1 game2 game3 whole sound wave wave_fuzz link0 link1 link2 link3 songs
fuzz:
	@$(B)/check fuzz 1000
fuzz_one:   # the processors in one piece
	@$(B)/check_one fuzz 1000
game1 game2 game3: game%:
	@set -o pipefail; $(B)/check "$(ROM)" $$(($* * 1000 - 999)) $$(($* * 1000)) | grep -v -e Loaded -e MARIO -e banks
whole:
	@$(B)/whole "$(ROM)" $(B)/theirs.bin 3000
sound:
	@set -o pipefail; $(B)/sound "$(ROM)" 5000 | grep -v -e Loaded -e MARIO -e banks
wave:       # the sound chip with its sound, and as WAVs in build/
	@set -o pipefail; $(B)/wave "$(ROM)" 5000 $(B)/wave.wav | grep -v -e Loaded -e MARIO -e banks
wave_fuzz:
	@$(B)/wave fuzz 300
link0 link1 link2 link3: link%:   # the sound chip over the SID's bus: as it is, writes lost, writes doubled, the chip started anew
	@$(B)/link "$(ROM)" $(B)/theirs.bin 6000 $*
tunes: $(B)/stune $(B)/album $(SPC)/kart/title.spc     # songs against LakeSnes'; WAV=1: also to be heard, in build/spc/wav
	@mkdir -p $(SPC)/wav; find $(SPC) -name '*.spc' -print0 | xargs -0 -n 3 -P 8 $(B)/stune $(or $(SECONDS),30) $(if $(WAV),$(SPC)/wav,-)
	@for d in $(SPC)/*/; do set -- "$$d"*.spc; [ ! -f "$$1" ] || { python3 $(ALBUM) $(B)/songs.alb "$$@" >/dev/null && $(B)/album $(B)/songs.alb "$$@"; } || exit 1; done
songs: $(B)/stune $(B)/album $(B)/voices   # one that waits for ENDX (test/song.py), without the game
	@$(B)/stune 20 - $(B)/endx.spc; $(B)/voices $(B)/endx.spc
	@python3 $(ALBUM) $(B)/endx.alb $(B)/endx.spc $(B)/endx.spc >/dev/null; $(B)/album $(B)/endx.alb $(B)/endx.spc $(B)/endx.spc
theirs: $(B)/theirs.bin
hot: $(B)/count $(B)/theirs.bin
	@head -c 64 $(B)/theirs.bin > $(B)/ipl.bin
	@node hot.js $(B)/count "$(ROM)" $(B)/ipl.bin
	@$(MAKE) --no-print-directory gen
gen:
	python3 gen65.py > w65ops.h
	python3 genspc.py > spcops.h
	python3 gen65.py hot65.txt > w65hot.h
	python3 genspc.py hotspc.txt > spchot.h

$(B)/%.o: $(LAKE)/%.c Makefile
	@mkdir -p $(B)
	@cc -O2 -w $(ONLY_$*) -c $< -o $@
$(B)/dsp1.o: $(TOOL)/dsp1.cpp $(TOOL)/smk.h
	@mkdir -p $(B)
	@c++ -std=c++11 -O2 -w -I $(GAME)/dsp1 -I $(TOOL) -c $< -o $@
THEIRS = $(NAMES:%=$(B)/%.o) $(B)/dsp1.o
$(B)/%hot.o: %.c $(HEAD)
	@mkdir -p $(B)
	$(CC) -DW65_HOT -DSPC_HOT -c $< -o $@
$(B)/%step.o: %.c $(HEAD)
	@mkdir -p $(B)
	$(CC) -DW65_STEP -DSPC_STEP -c $< -o $@
$(B)/spchotd.o $(B)/spcstepd.o: $(B)/spc%d.o: spc.c $(HEAD)
	@mkdir -p $(B)
	$(CC) -DSPC_$(if $(findstring hot,$*),HOT,STEP) -DSPC_DIRTY -c $< -o $@
$(B)/link: test/link.c slink.c schip.c console.c $(B)/w65hot.o $(B)/w65step.o $(B)/spchotd.o $(B)/spcstepd.o $(HEAD) $(B)/dsp1.o
	$(CC) $(filter %.c %.o,$^) -lc++ -lm -o $@
# songs (.spc, stune.c): the owner's own in build/spc in the repo's root, never in the repo; and some made from the game
$(B)/snap: test/snap.c test/plain.c test/game.h $(THEIRS)
	$(CC) test/snap.c test/plain.c $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $@
$(SPC)/kart/title.spc: $(B)/snap
	@mkdir -p $(SPC)/kart
	@seq 0 19 | xargs -n 1 -P 8 $(B)/snap "$(ROM)" $(SPC)/kart > /dev/null
$(B)/endx.spc: test/song.py
	@mkdir -p $(B)
	python3 $< $@
$(B)/stune: $(B)/endx.spc test/stune.c test/plain.c stune.c sdsp.c slink.c schip.c $(B)/spchotd.o $(B)/spcstepd.o $(HEAD) $(THEIRS)
	$(CC) test/stune.c test/plain.c stune.c sdsp.c slink.c schip.c $(B)/spchotd.o $(B)/spcstepd.o $(TOOL)/cart1.c $(THEIRS) -lc++ -lm -o $@
$(B)/voices: test/voices.c svoices.c stune.c sdsp.c $(B)/spchotd.o $(B)/spcstepd.o $(HEAD)
	$(CC) test/voices.c svoices.c stune.c sdsp.c $(B)/spchotd.o $(B)/spcstepd.o -o $@
$(B)/album: test/album.c salbum.c stune.c sdsp.c $(B)/spchotd.o $(B)/spcstepd.o $(HEAD)
	$(CC) test/album.c salbum.c stune.c sdsp.c $(B)/spchotd.o $(B)/spcstepd.o -o $@
$(B)/count: test/count.c console.c w65.c spc.c $(HEAD) $(B)/dsp1.o
	$(CC) -I. -DW65_COUNT -DSPC_COUNT test/count.c console.c w65.c spc.c $(B)/dsp1.o -lc++ -lm -o $@
$(B)/check_one: test/check.c w65.c spc.c $(HEAD) $(THEIRS)
	$(CC) test/check.c w65.c spc.c $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $@
$(B)/check: test/check.c $(OURS) $(HEAD) $(THEIRS)
	$(CC) test/check.c $(OURS) $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $@
$(B)/whole: test/whole.c console.c $(OURS) $(HEAD) $(B)/dsp1.o
	$(CC) test/whole.c console.c $(OURS) $(B)/dsp1.o -lc++ -lm -o $@
$(B)/sound: test/sound.c test/plain.c sdsp.c $(HEAD) $(THEIRS)
	$(CC) test/sound.c test/plain.c sdsp.c $(TOOL)/cart1.c $(THEIRS) -lc++ -lm -o $@
$(B)/wave: test/wave.c test/plain.c schip.c console.c $(OURS) $(HEAD) $(THEIRS)
	$(CC) test/wave.c test/plain.c schip.c console.c $(OURS) $(TOOL)/cart1.c $(THEIRS) -lc++ -lm -o $@
$(B)/theirs.bin: test/whole_lake.c test/plain.c test/game.h $(THEIRS)
	$(CC) test/whole_lake.c test/plain.c $(TOOL)/cart1.c $(TOOL)/sound1.c $(THEIRS) -lc++ -lm -o $(B)/whole_lake
	$(B)/whole_lake "$(ROM)" 3000 $@ > /dev/null

.PHONY: check fuzz fuzz_one hot game1 game2 game3 whole sound wave wave_fuzz link0 link1 link2 link3 tunes songs theirs gen
