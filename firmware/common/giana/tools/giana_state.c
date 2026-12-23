/* giana_state GAME.D64 giana.c64: the state for the clock (tools/serve.py) (make giana in firmware/controller) */
#include <stdio.h>
#include <stdlib.h>

#include "giana_boot.h"

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; }

int main(int argc, char **argv)
{
	static const char *const why[] = {
		[GIANA_NO_IMAGE] = "not a D64 disk image",
		[GIANA_NO_PROGRAM] = "no program on it that RUN could start",
		[GIANA_NO_STAGE] = "its program didn't get to stage 1: another game, or a version that loads more from the disk",
	};
	static _Alignas(8) uint8_t d64[300000], state[GIANA_STATE_SIZE];
	FILE *f;

	if (argc != 3) {
		fprintf(stderr, "usage: giana_state GAME.D64 giana.c64\n");
		return 2;
	}
	if (!(f = fopen(argv[1], "rb"))) { perror(argv[1]); return 1; }
	const size_t len = fread(d64, 1, sizeof d64, f);
	fclose(f);

	const enum giana_boot_result r = giana_boot(d64, len, state);
	if (r != GIANA_OK) {
		fprintf(stderr, "%s: %s\n", argv[1], why[r]);
		return 1;
	}
	if (!(f = fopen(argv[2], "wb")) || fwrite(state, sizeof state, 1, f) != 1 || fclose(f)) { perror(argv[2]); return 1; }
	printf("%s: the game at its title, %zu bytes\n", argv[2], sizeof state);
	return 0;
}
