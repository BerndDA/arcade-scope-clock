# Jack in the Dark as strokes on the clock: README.md
#   make get GAME=<zip or folder>  the engine (FITD) and the game's files from your copy, to build/jack (once)
#   make rooms    every camera's picture, its lines beside it: build/jack/still/rooms.png
#   make stills   the game at some moments, its lines beside it (KEYS=, FRAMES=: still.js)
#   make stats    the orbits over a stretch of the game (KEYS=)
#   make film     a film of it, the game beside the strokes, with its sounds: build/jack/film.mp4 (KEYS=, TO=<last tick>; film.js)
#   make play     the game in a window, its view on the clock, found on the network (CLOCK=<its address> if not)
JACK = $(abspath ../../../build/jack)
SOURCE = 543e22bc78b64405537ae545ecd382dcdf2c12b2
GAME ?=
CLOCK ?=
KEYS ?=
FRAMES ?=
TO ?=

play:
	node build.js
	cd $(JACK)/data && $(if $(CLOCK),JACK_CLOCK=$(CLOCK)) ../obj/jack_play

get:
	mkdir -p $(JACK)/data
	[ -d $(JACK)/fitd ] || git clone -q https://github.com/yaz0r/FITD $(JACK)/fitd
	git -C $(JACK)/fitd checkout -q $(SOURCE)
	[ -f $(JACK)/data/PERE.PAK ] || { [ -n "$(GAME)" ] || { echo "GAME=<your copy, a zip or a folder>"; exit 1; }; \
	  if [ -d "$(GAME)" ]; then cp "$(GAME)"/*.PAK "$(GAME)"/*.ITD $(JACK)/data/; else unzip -oqj "$(GAME)" '*.PAK' '*.ITD' -d $(JACK)/data; fi; }
	[ -f $(JACK)/data/PERE.PAK ]

rooms:
	node still.js --rooms

stills:
	node still.js $(if $(FRAMES),--frames=$(FRAMES)) $(if $(KEYS),--keys=$(KEYS))

stats:
	node still.js --stats $(if $(KEYS),--keys=$(KEYS))

film:
	node film.js $(if $(TO),--to=$(TO)) $(if $(KEYS),--keys=$(KEYS))

.PHONY: play get rooms stills stats film
