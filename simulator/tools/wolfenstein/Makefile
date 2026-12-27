# Wolfenstein 3D as strokes on the clock: README.md
#   make get      the engine (Intenseflow) and the shareware episode 1.4, to build/wolf (once)
#   make stills   a few places of the first level and of the game's demos as pictures, the game's own beside them: build/wolf/still
#   make screens  title, menus and a level's end, the game's own beside them
#   make wide     places, demos and screens as on a scope's 10 x 8 cm
#   make sheet    every wall picture and sprite, its lines beside it
#   make stats    the orbits over the game's four demos
#   make play     the game in a window, its view on the clock, found on the network (CLOCK=<its address> if not).
#                 PICTURE=1: the game's own picture, dithered, instead of strokes; ARGS="--tedlevel 2 --hard": the engine's own
WOLF = $(abspath ../../../build/wolf)
SOURCE = 93b9a74b4a89d80222dbaa91d446e42ae3c3c6f8
SHAREWARE = https://archive.org/download/Wolfenstein3d/Wolfenstein3dV14sw.ZIP
VSWAP_MD5 = 6efa079414b817c97db779cecfb081c9
CLOCK ?=
ARGS ?=
PICTURE ?=

play:
	node build.js
	mkdir -p $(WOLF)/run
	cd $(WOLF)/data && $(if $(PICTURE),WOLF_PICTURE=1) $(if $(CLOCK),WOLF_CLOCK=$(CLOCK)) ../obj-wolf_play/wolf_play --configdir $(WOLF)/run $(ARGS)

get:
	mkdir -p $(WOLF)/data
	[ -d $(WOLF)/intenseflow ] || git clone -q https://github.com/fabiangreffrath/intenseflow $(WOLF)/intenseflow
	git -C $(WOLF)/intenseflow checkout -q $(SOURCE)
	[ -f $(WOLF)/data/VSWAP.WL1 ] || { curl -fsSL -o $(WOLF)/wolf14.zip $(SHAREWARE) && unzip -oqj $(WOLF)/wolf14.zip '*.WL1' -x CONFIG.WL1 -d $(WOLF)/data; }
	[ "$$(md5 -q $(WOLF)/data/VSWAP.WL1)" = $(VSWAP_MD5) ]

stills:
	node still.js
	for d in 0 1 2 3; do node still.js --demo=$$d || exit 1; done

screens:
	node still.js --screens

wide:
	node still.js --wide
	node still.js --screens --wide
	for d in 0 1 2 3; do node still.js --demo=$$d --wide || exit 1; done

sheet:
	node still.js --sheet

stats:
	for d in 0 1 2 3; do node still.js --demo=$$d --stats || exit 1; done

.PHONY: play get stills screens wide sheet stats
