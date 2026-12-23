/* frogger_state GAME.D64 BASIC.ROM KERNAL.ROM frogger.c64: for the clock (tools/serve.py) (make frogger in firmware/controller) */
#include <stdio.h>

#include "frogger_boot.h"

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; }

static size_t load(const char *name, uint8_t *to, size_t max)
{
	FILE *f = fopen(name, "rb");

	if (!f) { perror(name); return 0; }
	const size_t n = fread(to, 1, max, f);
	fclose(f);
	return n;
}

int main(int argc, char **argv)
{
	static const char *const why[] = {
		[FROGGER_NO_ROMS] = "the ROMs don't start a C64",
		[FROGGER_NO_IMAGE] = "not a D64 disk image",
		[FROGGER_NO_GAME] = "none of its programs got to Frogger's playfield: another version, or one that loads more from the disk",
	};
	static _Alignas(8) uint8_t d64[300000], roms[C64_ROMS_SIZE + 1], state[FROGGER_STATE_SIZE];
	FILE *f;

	if (argc != 5) {
		fprintf(stderr, "usage: frogger_state GAME.D64 BASIC.ROM KERNAL.ROM frogger.c64\n");
		return 2;
	}
	if (load(argv[2], roms, 0x2001) != 0x2000 || load(argv[3], roms + 0x2000, 0x2001) != 0x2000) {
		fprintf(stderr, "the C64's BASIC and KERNAL ROM have 8192 bytes each\n");
		return 1;
	}
	const size_t len = load(argv[1], d64, sizeof d64);
	const enum frogger_boot_result r = frogger_boot(d64, len, roms, state);

	if (r != FROGGER_OK) {
		fprintf(stderr, "%s: %s\n", argv[1], why[r]);
		return 1;
	}
	if (!(f = fopen(argv[4], "wb")) || fwrite(state, sizeof state, 1, f) != 1 || fclose(f)) { perror(argv[4]); return 1; }
	printf("%s: the game at its start, with the C64's ROMs, %zu bytes\n", argv[4], sizeof state);
	return 0;
}
