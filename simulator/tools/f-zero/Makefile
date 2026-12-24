# F-Zero as strokes: README.md
#   make get       the emulator (LakeSnes), to build/snes (once; Mario Kart's)
#   make play      the game in a window, straight to the first race, and beside it the simulated clock (Chrome)
#                  CLOCK=1 or its address: also on the clock over Wi-Fi; MENUS=1: from the title on; COURSE=1 to 7: alone on a course of PRACTICE
#   make stills    a race beside the game's own picture: build/snes/fzero/still; COURSE=1 to 7; ROUND=1: the round screen
#   make scenes    the menus, the words over a race and its end in the same way, all on one sheet: build/snes/fzero/scenes/all.png
MENUS ?=
COURSE ?=
ROUND ?=
CLOCK ?=

play:
	$(if $(CLOCK),FZ_CLOCK=$(CLOCK)) node play.js $(if $(COURSE),--course=$(COURSE)) $(if $(MENUS),--menus)

get:
	$(MAKE) -C ../mario-kart get

stills:
	node still.js $(if $(COURSE),--course=$(COURSE) 1900 2100 2250 2400) $(if $(ROUND),--round)

scenes:
	node still.js --scenes $(if $(ROUND),--round)

.PHONY: play get stills scenes
