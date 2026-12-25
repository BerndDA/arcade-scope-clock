# Super Mario World as strokes: README.md
#   make get       the emulator (LakeSnes), to build/snes (once; Mario Kart's)
#   make play      the game in a window and beside it the simulated clock (Chrome)
#                  LEVEL=2A: straight into a level (its number on the map, $01 to $5C); CLOCK=1 or its address: also on the clock over Wi-Fi
#   make scenes    title, maps, levels beside the game's own pictures, all on one sheet: build/snes/smw/scenes/all.png; ROUND=1: the round screen
#   make check     flies through all 92 levels of the maps, with the sanitizers, and counts the orbits
LEVEL ?=
CLOCK ?=
ROUND ?=

play:
	$(if $(CLOCK),SMW_CLOCK=$(CLOCK)) node play.js $(if $(LEVEL),--level=$(LEVEL))

get:
	$(MAKE) -C ../mario-kart get

scenes:
	node still.js $(if $(ROUND),--round)

check:
	node build.js

.PHONY: play get scenes check
