# Doom as strokes on the clock: README.md
#   make get      Doom's source (doomgeneric) and the shareware episode's WAD, to build/doom (once)
#   make play     Doom in a window, its view on the clock, found on the network (CLOCK=<its address> if not).
#                 PICTURE=1: the game's own picture, dithered, instead of strokes, to compare
#                 ARGS="-warp 1 3 -skill 3": Doom's own arguments
#   make stills   a few places of E1M1, the title and the menus as pictures, Doom's own beside them: build/doom/still
#   make stats    the orbits over the game's three demos
#   make check    the sender against a stand-in for the clock on this Mac
DOOM = $(abspath ../../../build/doom)
SOURCE = e257a09527062bfb986b6e5e0780839b6cbd5b71
DEBIAN = https://deb.debian.org/debian/pool/non-free/d/doom-wad-shareware/doom-wad-shareware_1.9.fixed.orig.tar.gz
WAD_MD5 = f0cefca49926d00903cf57551d901abe
CLOCK ?=
ARGS ?=
PICTURE ?=

play: build
	mkdir -p $(DOOM)/run
	cd $(DOOM)/run && $(if $(PICTURE),DOOM_PICTURE=1) DOOM_CLOCK=$(CLOCK) ../obj-sound/doom_play -iwad $(DOOM)/wad/doom1.wad -config $(DOOM)/run/doom.cfg $(ARGS)

build:
	node build.js

get:
	mkdir -p $(DOOM)/wad
	[ -d $(DOOM)/doomgeneric ] || git clone -q https://github.com/ozkl/doomgeneric $(DOOM)/doomgeneric
	git -C $(DOOM)/doomgeneric checkout -q $(SOURCE)
	[ -f $(DOOM)/wad/doom1.wad ] || curl -fsSL $(DEBIAN) | tar xzO doom-wad-shareware-1.9.fixed/doom1.wad > $(DOOM)/wad/doom1.wad
	[ "$$(md5 -q $(DOOM)/wad/doom1.wad)" = $(WAD_MD5) ]

stills:
	node still.js
	node still.js --menus

stats:
	for d in 1 2 3; do node still.js --demo=$$d --stats || exit 1; done

check: build
	node check.js

.PHONY: play build get stills stats check
