# THRUST from a disk image, on the Mac.
#   make                 build-host/thrust_state: GAME.D64 to the state (with the C64's ROMs) for the clock's flash
#                        (make thrust D64=... in ../../controller runs it)
#   make check           the code with the sanitizers, the C64's picture against a plain one, and with D64=GAME.D64 the
#                        game: from the disk to the title, a crash into the rock, random play (without one that part is
#                        skipped; the game isn't in the repo). ROMS=dir: the C64's, by default from our VICE (make vice
#                        in ../../vice). PPM=dir: pictures as the beam draws them
CFLAGS = -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -I. -I../c64 -DC64_GAME -DC64_GAME_BOOT
C64 = ../c64/c64.c ../c64/c64.h ../c64/cpu6502.c ../c64/cpu6502.h ../c64/d64.c ../c64/d64.h ../c64/c64pic.c ../c64/c64pic.h
D64 ?=
PPM ?=
ROMS ?= ../../vice/build-vice/data/C64

build-host/thrust_state: tools/thrust_state.c thrust_boot.c thrust_game.c $(wildcard *.h) $(C64)
	@mkdir -p build-host
	cc -O2 $(CFLAGS) -o $@ tools/thrust_state.c thrust_boot.c thrust_game.c ../c64/d64.c ../c64/c64.c

build-host/thrust_test: test/thrust_test.c thrust_boot.c thrust_game.c $(wildcard *.h) $(C64)
	@mkdir -p build-host
	cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $(CFLAGS) -o $@ test/thrust_test.c thrust_boot.c thrust_game.c \
		../c64/d64.c ../c64/c64.c ../c64/c64pic.c -lm

check: build-host/thrust_test
	PPM="$(PPM)" build-host/thrust_test "$(D64)" $(ROMS)/basic-901226-01.bin $(ROMS)/kernal-901227-03.bin

clean:
	rm -rf build-host

.PHONY: check clean
