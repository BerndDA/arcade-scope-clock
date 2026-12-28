# Super Mario Land's picture, on the Mac, with your own ROM.
#   make check ROM=game.gb                          every level, tube and scope: how many orbits; the sanitizers on
#   make still ROM=game.gb LEVEL=0 FRAMES="500 900" build-host/still.png: beside the Game Boy's own picture. LEVEL -1
#                                                   (the title) to 11; HIGH=1: the player is carried along up there;
#                                                   SCOPE=1: on a scope's 10 x 8 cm instead of the tube
CFLAGS = -std=c11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wdouble-promotion -Werror -I. -I../scope -I../gameboy
ROM ?=
LEVEL ?= 0
FRAMES ?= 500 900

build-host/marioland_test: test/marioland_test.c marioland.c marioland.h ../gameboy/gameboy.c ../gameboy/gameboy.h ../gameboy/gb2sid.c ../gameboy/gb2sid.h ../scope/dlist.c ../scope/sprite.c ../scope/scope.h
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/marioland_test.c marioland.c ../gameboy/gb2sid.c ../scope/dlist.c ../scope/sprite.c -lm

check: build-host/marioland_test
	build-host/marioland_test $(if $(ROM),"$(ROM)")

still: build-host/marioland_test
	$(if $(HIGH),HIGH=1) $(if $(SCOPE),SCOPE=1) build-host/marioland_test "$(ROM)" build-host/s $(LEVEL) $(FRAMES)
	node test/still.js build-host/still.png build-host/s $(FRAMES) $(if $(SCOPE),--scope)

clean:
	rm -rf build-host

.PHONY: check still clean
