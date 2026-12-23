# The Vectrex core on the Mac.
#   make check BIOS=bios.bin [CART=game.bin] [SECONDS=60]   with the sanitizers: the BIOS (Mine Storm without
#                        a cartridge) for SECONDS, what it draws, the sound; SVG=dir: pictures of some frames
#   make bench BIOS=bios.bin [CART=game.bin]                   the same at -O2: the time a frame takes
#   DIGEST=file: a hash of every frame (lines, sound, PC) into it; REF=file: compared with it, the first frame that differs
#   LINES=file: every line into it; LREF=file: compared with it, the sound and the PC exactly, the lines within TOL (8)
#   ASYNC=1: the analog side in a thread of its own, as on the controller's core 1
#   PRESS=200,250: no input but button 4 for 5 frames at those frames (otherwise a player's now and then);
#   PERSEC=1: each second's time a frame, its lines and the PC, to find the heavy parts
#   SIDOUT=file: the AY as SID writes (ay2sid.c) into it, a line each: cycle, register, value
#   make sound [CART=game.bin] [SECONDS=60] [OLD=old.sid] [MODEL=6581]   WAVs: the AY's own sound (build-host/sound-ay.wav),
#                        the SID's (-sid.wav), and every 4 s by the one, then the other (-ab.wav); OLD: another SIDOUT between the two
# The ROMs aren't in the repo (server/vectrex/ is a good place for yours).
CFLAGS = -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -I.
SRC = vectrex.c e6809.c ay2sid.c
BIOS ?= ../../../server/vectrex/bios.bin
CART ?=
SECONDS ?= 60
SVG ?=
DIGEST ?=
REF ?=
LINES ?=
LREF ?=
TOL ?=
ASYNC ?=
PERSEC ?=
PRESS ?=
SIDOUT ?=
OLD ?=
MODEL ?= 6581

build-host/vectrex_test: test/vectrex_test.c $(SRC) vectrex.h e6809.h ay2sid.h
	@mkdir -p build-host
	cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $(CFLAGS) -o $@ test/vectrex_test.c $(SRC) -lm

build-host/vectrex_bench: test/vectrex_test.c $(SRC) vectrex.h e6809.h ay2sid.h
	@mkdir -p build-host
	cc -O2 $(CFLAGS) -o $@ test/vectrex_test.c $(SRC) -lm

check: build-host/vectrex_test
	SVG="$(SVG)" DIGEST="$(DIGEST)" REF="$(REF)" LINES="$(LINES)" LREF="$(LREF)" TOL="$(TOL)" ASYNC="$(ASYNC)" PERSEC="$(PERSEC)" PRESS="$(PRESS)" SIDOUT="$(SIDOUT)" build-host/vectrex_test "$(BIOS)" "$(CART)" $(SECONDS)

bench: build-host/vectrex_bench
	DIGEST="$(DIGEST)" REF="$(REF)" LINES="$(LINES)" LREF="$(LREF)" TOL="$(TOL)" ASYNC="$(ASYNC)" PERSEC="$(PERSEC)" PRESS="$(PRESS)" SIDOUT="$(SIDOUT)" build-host/vectrex_bench "$(BIOS)" "$(CART)" $(SECONDS)

sound: build-host/vectrex_bench
	PRESS="$(PRESS)" RAWOUT=build-host/sound.raw SIDOUT=build-host/sound.sid build-host/vectrex_bench "$(BIOS)" "$(CART)" $(SECONDS)
	node test/sound.js build-host/sound $(MODEL) $(OLD)

clean:
	rm -rf build-host

.PHONY: check bench sound clean
