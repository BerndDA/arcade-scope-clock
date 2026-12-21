# GIANA SISTERS from a disk image, on the Mac.
#   make                 build-host/giana_state: GAME.D64 to the state for the clock's flash
#                        (make giana D64=... in ../../controller runs it)
#   make check           the code with the sanitizers: broken images, and with D64=GAME.D64 a minute of the
#                        demo (without one that part is skipped; the game isn't in the repo)
VICE = ../../../vice/vice/src
CFLAGS = -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -I. -I../c64 -I../scope -DC64_GAME -DC64_GAME_BOOT
D64 ?=

build-host/giana_state: tools/giana_state.c giana_boot.c giana_boot.h ../c64/d64.c ../c64/d64.h ../c64/c64.c ../c64/c64.h ../c64/cpu6502.c ../c64/cpu6502.h
	@mkdir -p build-host
	cc -O2 $(CFLAGS) -o $@ tools/giana_state.c giana_boot.c ../c64/d64.c ../c64/c64.c

build-host/giana_test: test/giana_test.c giana_boot.c giana_game.c ../c64/d64.c ../c64/d64.h $(wildcard *.h ../scope/*.c ../scope/*.h) ../c64/c64.c ../c64/c64.h $(VICE)/video/scopegame.c $(VICE)/video/scopegame-atlas.h
	@mkdir -p build-host
	cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $(CFLAGS) -I$(VICE) -o $@ test/giana_test.c giana_boot.c giana_game.c ../c64/d64.c \
		../c64/c64.c $(wildcard ../scope/*.c) $(VICE)/video/scopegame.c -lm

check: build-host/giana_test
	build-host/giana_test "$(D64)"

clean:
	rm -rf build-host

.PHONY: check clean
