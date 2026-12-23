# Super Mario Kart as strokes: README.md
#   make get      the emulator (LakeSnes) and the DSP-1's emulation (bsnes), to build/snes (once)
#   make play     the game in a window, its race in the viewer page (Chrome); MENUS=1: from the title on;
#                 CLOCK=1 or its address: on the clock over Wi-Fi; SOUND=pcm: there the SNES' own sound instead of the SID's
#                 SCENE=NAME: straight to a scene, from the list below
#   make menus    the scenes beside the races, each beside the game's own picture: build/snes/menus; SCOPE=1: 10 x 8 cm
#   make stills   a race in the first track beside the game's own picture: build/snes/still; SCOPE=1: 10 x 8 cm
#   make sound    its sound, the game's own and the SID's, as WAVs: build/snes/sound
#
# Scenes: make play SCENE=podium, also with CLOCK=1 (the ways to them: scenes.js; nothing is saved from there)
#   title         the title, PUSH B                     menu          its questions, at 50cc or 100cc
#   driver        the choice of a driver                twoplayers    the same for two
#   cup           the choice of a cup                   courses       a time trial's choice of a course
#   start         round 1, Lakitu with the lights       finish        over the line: who is home, the lap times
#   results       the times of a race                   standings     the points after it
#   podium        the winners (20 s the first time)     record        the lap times after a time trial
#   giveup        GIVE UP? in a race that waits         rankedout     RANKED OUT, retry or end
SNES = $(abspath ../../../build/snes)
LAKE = 048a0d72568668f74e0cdf371dcd9e8efd614965
BSNES = 11fa5e7608b6cc887d900541feef38a5947a8c6f
DSP1 = https://raw.githubusercontent.com/bsnes-emu/bsnes/$(BSNES)/bsnes/sfc/coprocessor/dsp1
MENUS ?=
CLOCK ?=
SOUND ?=
SCOPE ?=
SCENE ?=

play:
	$(if $(CLOCK),SMK_CLOCK=$(CLOCK)) $(if $(SOUND),SMK_SOUND=$(SOUND)) node play.js $(if $(SCENE),--scene=$(SCENE)) $(if $(MENUS),--menus)

get:
	mkdir -p $(SNES)/dsp1
	[ -d $(SNES)/lakesnes ] || git clone -q https://github.com/dinkc64/LakeSnes $(SNES)/lakesnes
	git -C $(SNES)/lakesnes checkout -q $(LAKE)
	for f in dsp1emu.cpp dsp1emu.hpp; do [ -f $(SNES)/dsp1/$$f ] || curl -fsSL -o $(SNES)/dsp1/$$f $(DSP1)/$$f || exit 1; done

stills:
	node still.js $(if $(SCOPE),--scope)

menus:
	node menus.js $(if $(SCOPE),--scope)

sound:
	node sound.js

.PHONY: play get stills menus sound
