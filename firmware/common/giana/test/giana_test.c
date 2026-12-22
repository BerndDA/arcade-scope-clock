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
	expect("not a state", giana_game_start((const struct c64_state *)state, false), false);

	FILE *f = argc > 1 && argv[1][0] ? fopen(argv[1], "rb") : NULL;
	if (!f) { printf("no disk image (D64=): the game itself not tried\n"); return 0; }
	const size_t len = fread(d64, 1, sizeof d64, f);
	fclose(f);
	expect("the game: to stage 1", giana_boot(d64, len, state), GIANA_OK);

	int stage = 0, title = 0, orbits = 0, most = 0, first = 0;
	expect("its state", giana_game_start((const struct c64_state *)state, false), true);
	writes = 0;
	for (int i = 0; i < 3000; i++) {
		if (!giana_game_demo((uint32_t)rand())) expect("it runs on", 0, 1);
		title += giana_game_title();
		stage += giana_game_shapes() >= 0 && !giana_game_title();
		if (stage == 1 && !first) first = i;
		scope_dl_begin(&dl, 0.0f, 0.0f);
		giana_game_draw(&dl, true, "A", "B");
		orbits = 0;
		for (int k = 0; k < dl.n; k++) orbits += dl.items[k].orbits;
		if (orbits > most) most = orbits;
	}
	printf("a minute of the demo: %d frames of the title, from %d on %d in a stage, at most %d orbits, %d SID writes\n", title, first, stage, most, writes);
	expect("it plays", title > 600 && stage > 1800 && writes > 10000 && dl.dropped == 0, 1);

	/* The player: a short press at the title starts it, and go does without one */
	for (int go = 0; go < 2; go++) {
		int t = 0;

		giana_game_start((const struct c64_state *)state, go);
		while (t < 600 && !(giana_game_stage() && giana_game_shapes() >= 0)) {
			giana_game_play(false, false, false, !go && t >= 100 && t < 103, false);
			t++;
		}
		printf("%s: stage 1 after %d frames\n", go ? "straight on" : "a press at frame 100", t);
		expect("it starts", t < 600, 1);
	}
	/* Two players: fire at the title. Nobody moves but to the right, so both lose life after life, in turn */
	int turns = 0, wrong = 0, overs = 0;
	bool was = true, in = false, over = false;
	giana_game_start((const struct c64_state *)state, false);
	for (int i = 0; i < 40000 && !(i > 200 && giana_game_title()); i++) {
		const bool st = giana_game_stage() && giana_game_shapes() >= 0, end = giana_game_shapes() < 0 && giana_game_over();

		if (st && !in) {
			turns++;
			wrong += giana_game_maria() == was;
			was = giana_game_maria();
		}
		in = st;
		overs += end && !over;
		over = end;
		giana_game_play(false, st, false, false, (i >= 100 && i < 103) || (end && i % 100 < 3));
	}
	giana_game_play(false, false, false, false, false);
	printf("two players: %d turns, %d high-score tables\n", turns, overs);
	expect("they take turns, to the end of both", turns == 8 && !wrong && giana_game_title() && !giana_game_two(), true);
	giana_game_start((const struct c64_state *)state, false);
	for (int i = 0; i < 1000; i++) giana_game_play(false, false, false, false, false);
	expect("untouched, the title stays", giana_game_title(), true);
	int t = 1000;
	while (t < 10000 && !giana_game_idle()) {
		giana_game_play(false, false, false, false, false);
		t++;
	}
	printf("the title's song twice: %d frames\n", t);
	expect("then nobody plays", giana_game_title() && t > 7296 && t < 7396, true);
	giana_game_start((const struct c64_state *)state, true);
	for (t = 0; t < 10000 && !giana_game_idle(); t++) giana_game_play(false, t == 400, false, false, false);
	printf("a button in stage 1 at frame 400: nobody plays at %d\n", t);
	expect("a minute later", t > 3390 && t < 3410, true);
	return 0;
}
