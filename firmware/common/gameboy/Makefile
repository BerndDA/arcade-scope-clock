# The Game Boy on the Mac.
#   make check                 the CPU's and the picture's test ROMs (downloaded from Peanut-GB on the first run), the lines
#   make still ROM=game.gb     what the beam draws, beside the Game Boy's picture: build-host/still.pgm
#                              FRAMES=600 when; PRESS="S@200 A@300" buttons (test/gameboy_test.c)
#   make sound ROM=game.gb     its sound as the Game Boy plays it and as the SID does: build-host/sound-gb.wav, -sid.wav,
#                              -ab.wav (in turn, 4 s each). SECONDS=60, PRESS as above, MODEL=8580
CFLAGS = -std=c11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wdouble-promotion -Werror -I.
PEANUT = https://raw.githubusercontent.com/deltabeard/Peanut-GB/d0bcca771c83a2638c93a9ae61f3d51f226dc905/test
ROMS = build-host/cpu_instrs build-host/instr_timing build-host/dmg-acid2.gb
ROM ?=
FRAMES ?= 600
PRESS ?=
SECONDS ?= 60
MODEL ?= 6581

build-host/gameboy_test: test/gameboy_test.c gameboy.c gb2sid.c gbraster.c gameboy.h gb2sid.h peanut_gb/peanut_gb.h
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/gameboy_test.c gb2sid.c gbraster.c -lm

build-host/sound_test: test/sound_test.c gameboy.c gb2sid.c gameboy.h gb2sid.h peanut_gb/peanut_gb.h
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/sound_test.c gb2sid.c -lm

# The ROMs are C arrays there
$(ROMS):
	@mkdir -p build-host
	curl -fsSL $(PEANUT)/$(notdir $@).h | grep -oE '0x[0-9a-fA-F]{2}' | cut -c3- | xxd -r -p > $@.part && [ -s $@.part ] && mv $@.part $@

check: build-host/gameboy_test build-host/sound_test $(ROMS)
	build-host/sound_test check
	build-host/gameboy_test check $(ROMS)

still: build-host/gameboy_test
	build-host/gameboy_test still "$(ROM)" build-host/still.pgm $(FRAMES) $(PRESS)

sound: build-host/sound_test
	build-host/sound_test play "$(ROM)" build-host/sound $(SECONDS) $(PRESS)
	node test/sound.js build-host/sound $(MODEL)

clean:
	rm -rf build-host

.PHONY: check still sound clean
