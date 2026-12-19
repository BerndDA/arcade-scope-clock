# BUBBLE BOBBLE from a disk image, on the Mac.
#   make                 build-host/bubble_state: GAME.D64 to the state for the clock's flash
#                        (make bubble D64=... in ../../controller runs it)
#   make check           the code with the sanitizers, and with D64=GAME.D64 the game: from the disk to level 1,
#                        ten minutes of the demo (without one that part is skipped; the game isn't in the repo).
#                        SVG=dir: pictures of it
CFLAGS = -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -I. -I../c64 -I../scope -DC64_GAME -DC64_GAME_BOOT
C64 = ../c64/c64.c ../c64/c64.h ../c64/cpu6502.c ../c64/cpu6502.h ../c64/d64.c ../c64/d64.h
D64 ?=
SVG ?=

build-host/bubble_state: tools/bubble_state.c bubble_boot.c $(wildcard *.h) $(C64)
	@mkdir -p build-host
	cc -O2 $(CFLAGS) -o $@ tools/bubble_state.c bubble_boot.c ../c64/d64.c ../c64/c64.c

build-host/bubble_test: test/bubble_test.c bubble_boot.c bubble_game.c ember.c $(wildcard *.h ../scope/*.c ../scope/*.h) $(C64)
	@mkdir -p build-host
	cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $(CFLAGS) -o $@ test/bubble_test.c bubble_boot.c bubble_game.c ember.c \
		../c64/d64.c ../c64/c64.c $(wildcard ../scope/*.c) -lm

check: build-host/bubble_test
	SVG="$(SVG)" build-host/bubble_test "$(D64)"

clean:
	rm -rf build-host

.PHONY: check clean
