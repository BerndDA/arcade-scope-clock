# BOULDER DASH from a disk image, on the Mac.
#   make                 build-host/boulder_state: GAME.D64 to the state (with the C64's ROMs) for the clock's flash
#                        (make boulder D64=... in ../../controller runs it)
#   make check           the code with the sanitizers, and with D64=GAME.D64 the game: from the disk to the title,
#                        its demo, and random play in all caves (without one that part is skipped; the game isn't in the repo).
#                        ROMS=dir: the C64's, by default from our VICE (make vice in ../../vice). SVG=dir: pictures of it
CFLAGS = -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -I. -I../c64 -I../scope -DC64_GAME -DC64_GAME_BOOT
C64 = ../c64/c64.c ../c64/c64.h ../c64/cpu6502.c ../c64/cpu6502.h ../c64/d64.c ../c64/d64.h
D64 ?=
SVG ?=
ROMS ?= ../../vice/build-vice/data/C64

build-host/boulder_state: tools/boulder_state.c boulder_boot.c $(wildcard *.h) $(C64)
	@mkdir -p build-host
	cc -O2 $(CFLAGS) -o $@ tools/boulder_state.c boulder_boot.c ../c64/d64.c ../c64/c64.c

build-host/boulder_test: test/boulder_test.c boulder_boot.c boulder_game.c $(wildcard *.h ../scope/*.c ../scope/*.h) $(C64)
	@mkdir -p build-host
	cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $(CFLAGS) -o $@ test/boulder_test.c boulder_boot.c boulder_game.c \
		../c64/d64.c ../c64/c64.c $(wildcard ../scope/*.c) -lm

check: build-host/boulder_test
	SVG="$(SVG)" build-host/boulder_test "$(D64)" $(ROMS)/basic-901226-01.bin $(ROMS)/kernal-901227-03.bin

clean:
	rm -rf build-host

.PHONY: check clean
