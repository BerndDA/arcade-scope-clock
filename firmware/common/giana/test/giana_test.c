/* make check: broken disk images must be refused, a good one (if there is one) must boot and play */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "giana_boot.h"
#include "giana_game.h"

static uint8_t d64[300000];
static _Alignas(8) uint8_t state[GIANA_STATE_SIZE];
static int writes;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; writes++; }

static void expect(const char *what, int got, int want)
{
	printf("%-44s %s\n", what, got == want ? "ok" : "WRONG");
	if (got != want) exit(1);
}

/* An image with one program in the directory, at track 1 sector 0 */
static void image(const uint8_t *prg, int n)
{
	uint8_t *dir = d64 + 358 * 256;

	memset(d64, 0, sizeof d64);
	d64[357 * 256 + 2] = 'A';
	dir[1] = 0xff;
	dir[2] = 0x82;
	dir[3] = 1;
	d64[1] = (uint8_t)(n + 1);
	memcpy(d64 + 2, prg, (size_t)n);
}

int main(int argc, char **argv)
{
	static const uint8_t loop[] = {0x01, 0x08, 0x0b, 0x08, 0x0a, 0x00, 0x9e, '2', '0', '6', '1', 0, 0, 0, 0x4c, 0x0d, 0x08};
	static const uint8_t jam[] = {0x01, 0x08, 0x0b, 0x08, 0x0a, 0x00, 0x9e, '2', '0', '6', '1', 0, 0, 0, 0x02};
	static struct scope_dl dl;

	expect("an empty file", giana_boot(d64, 0, state), GIANA_NO_IMAGE);
	expect("zeros", giana_boot(d64, 174848, state), GIANA_NO_IMAGE);
	image(loop, 0);
	expect("an empty program", giana_boot(d64, 174848, state), GIANA_NO_PROGRAM);
	image(loop, 9);
	expect("a program cut off in its SYS", giana_boot(d64, 174848, state), GIANA_NO_STAGE);
	image(loop, sizeof loop);
	expect("another program", giana_boot(d64, 174848, state), GIANA_NO_STAGE);
	image(jam, sizeof jam);
	expect("one that stops the CPU", giana_boot(d64, 174848, state), GIANA_NO_STAGE);
	image(loop, sizeof loop);
	d64[0] = 1; d64[1] = 0;
	expect("a file that bites its tail", giana_boot(d64, 174848, state), GIANA_NO_PROGRAM);
	image(loop, sizeof loop);
	d64[358 * 256] = 18; d64[358 * 256 + 1] = 1; d64[358 * 256 + 3] = 77;
	expect("a directory that bites its tail", giana_boot(d64, 174848, state), GIANA_NO_PROGRAM);
	expect("not a state", giana_game_start((const struct c64_state *)state), false);

	FILE *f = argc > 1 && argv[1][0] ? fopen(argv[1], "rb") : NULL;
	if (!f) { printf("no disk image (D64=): the game itself not tried\n"); return 0; }
	const size_t len = fread(d64, 1, sizeof d64, f);
	fclose(f);
	expect("the game: to stage 1", giana_boot(d64, len, state), GIANA_OK);

	int stage = 0, orbits = 0, most = 0;
	expect("its state", giana_game_start((const struct c64_state *)state), true);
	writes = 0;
	for (int i = 0; i < 3000; i++) {
		if (!giana_game_demo((uint32_t)rand())) expect("it runs on", 0, 1);
		stage += giana_game_shapes() >= 0;
		scope_dl_begin(&dl, 0.0f, 0.0f);
		giana_game_draw(&dl, true, "PRESS A");
		orbits = 0;
		for (int k = 0; k < dl.n; k++) orbits += dl.items[k].orbits;
		if (orbits > most) most = orbits;
	}
	printf("a minute of the demo: %d of 3000 frames in a stage, at most %d orbits, %d SID writes\n", stage, most, writes);
	expect("it plays", stage > 2000 && writes > 10000 && dl.dropped == 0, 1);
	return 0;
}
