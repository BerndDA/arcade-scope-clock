/* bubble_state GAME.D64 bubble.c64: the state for the clock (tools/serve.py) (make bubble in firmware/controller) */
#include <stdio.h>

#include "bubble_boot.h"

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; }

int main(int argc, char **argv)
{
	static const char *const why[] = {
		[BUBBLE_NO_IMAGE] = "not a D64 disk image",
		[BUBBLE_NO_PROGRAM] = "no program on it that RUN could start",
		[BUBBLE_NO_LEVEL] = "its program didn't get to level 1: another game, or a version that loads more from the disk",
	};
	static _Alignas(8) uint8_t d64[300000], state[BUBBLE_STATE_SIZE];
	FILE *f;

	if (argc != 3) {
		fprintf(stderr, "usage: bubble_state GAME.D64 bubble.c64\n");
		return 2;
	}
	if (!(f = fopen(argv[1], "rb"))) { perror(argv[1]); return 1; }
	const size_t len = fread(d64, 1, sizeof d64, f);
	fclose(f);

	const enum bubble_boot_result r = bubble_boot(d64, len, state);
	if (r != BUBBLE_OK) {
		fprintf(stderr, "%s: %s\n", argv[1], why[r]);
		return 1;
	}
	if (!(f = fopen(argv[2], "wb")) || fwrite(state, sizeof state, 1, f) != 1 || fclose(f)) { perror(argv[2]); return 1; }
	printf("%s: the game at the start of level 1, %zu bytes\n", argv[2], sizeof state);
	return 0;
}
