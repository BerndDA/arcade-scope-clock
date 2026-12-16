/* make check: what isn't the game must be refused, the game (if there is one) must boot and play level 1.
   SVG=dir: pictures of the demo, every 5 s, as the beam draws them */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bubble_boot.h"
#include "bubble_game.h"

static uint8_t d64[300000];
static _Alignas(8) uint8_t state[BUBBLE_STATE_SIZE];
static int writes;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; writes++; }

static void expect(const char *what, int got, int want)
{
	printf("%-44s %s\n", what, got == want ? "ok" : "WRONG");
	if (got != want) exit(1);
}

static int orbits(const struct scope_dl *dl)
{
	int n = 0;

	for (int k = 0; k < dl->n; k++) n += dl->items[k].orbits;
	return n;
}

static void svg(const struct scope_dl *dl, const char *dir, int i)
{
	char name[300];

	snprintf(name, sizeof name, "%s/%05d.svg", dir, i);
	FILE *f = fopen(name, "w");
	if (!f) return;
	fprintf(f, "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-1.4 -1.4 2.8 2.8' width='700' height='700'><rect x='-1.4' y='-1.4' width='2.8' height='2.8'/>"
	           "<circle r='1.3' fill='none' stroke='#333' stroke-width='.005'/><g fill='none' stroke='#5f8' stroke-linecap='round'>");
	for (int k = 0; k < dl->n; k++) {
		const struct scope_orbit *o = &dl->items[k];
		float cx, cy, rx, ry;

		scope_orbit_shape(dl, o, &cx, &cy, &rx, &ry);
		for (int oct = 0; oct < 8; oct++) {
			if (!(o->mask >> oct & 1)) continue;
			fprintf(f, "<path stroke-width='.009' opacity='%.2f' d='", (double)fminf(1.0f, 0.15f * (float)o->orbits / fmaxf(o->path_len, 0.1f) + 0.3f));
			for (int p = 0; p <= 6; p++) {
				const float a = ((float)oct + (float)p / 6.0f) * SCOPE_TAU / 8.0f;
				const float w = o->mux == SCOPE_MUX_COS ? sinf(a) : o->mux == SCOPE_MUX_SIN ? -cosf(a) : o->mux == SCOPE_MUX_NSIN ? cosf(a) : 0.0f;

				fprintf(f, "%c%.4f %.4f", p ? 'L' : 'M', (double)(cx - rx * cosf(a)), (double)-(cy + ry * w));
			}
			fprintf(f, "'/>");
		}
	}
	fprintf(f, "</g></svg>\n");
	fclose(f);
}

int main(int argc, char **argv)
{
	static struct scope_dl dl;
	const char *dir = getenv("SVG");

	expect("an empty file", bubble_boot(d64, 0, state), BUBBLE_NO_IMAGE);
	expect("zeros", bubble_boot(d64, 174848, state), BUBBLE_NO_IMAGE);
	expect("not a state", bubble_game_start((const struct c64_state *)state), false);

	FILE *f = argc > 1 && argv[1][0] ? fopen(argv[1], "rb") : NULL;
	if (!f) { printf("no disk image (D64=): the game itself not tried\n"); return 0; }
	const size_t len = fread(d64, 1, sizeof d64, f);
	fclose(f);
	expect("the game: to level 1", bubble_boot(d64, len, state), BUBBLE_OK);

	/* Five minutes of the demo, at each tube's gain */
	for (int tube = 0; tube < 2; tube++) {
		int most = 0, sum = 0, n = 0, cleared = 0, lost = 0;

		expect("its state", bubble_game_start((const struct c64_state *)state), true);
		expect("three monsters", bubble_game_monsters(), 3);
		writes = 0;
		for (int i = 0; i < 15000; i++) {
			if (!bubble_game_demo((uint32_t)rand())) expect("it runs on", 0, 1);
			scope_dl_round(&dl, SCOPE_TUBE_R);
			scope_dl_gain(&dl, tube ? SCOPE_DG7_74A_GAIN_X : 1.0f, tube ? SCOPE_DG7_74A_GAIN_Y : 1.0f);
			scope_dl_begin(&dl, 0.0f, 0.0f);
			bubble_game_draw(&dl, i & 1, "PRESS A");
			const int o = orbits(&dl);
			if (o > most) most = o;
			sum += o;
			n++;
			if (dl.dropped) expect("all shapes fit", 0, 1);
			if (dir && *dir && !tube && i % 250 == 120) svg(&dl, dir, i);
			if (bubble_game_demo_over()) {
				cleared += bubble_game_cleared();
				lost += bubble_game_lost();
				bubble_game_start((const struct c64_state *)state);
			}
		}
		cleared += bubble_game_cleared();
		lost += bubble_game_lost();
		printf("%s, 5 min of the demo: %d orbits, at most %d; level 1 done %d times, %d games lost; %d SID writes\n",
		       tube ? "DG7-74A" : "DG7-32", sum / n, most, cleared, lost, writes);
		expect("it plays", cleared > 0 && writes > 10000 && most <= SCOPE_ORBITS_PER_FRAME, 1);
	}

	int t = 0;
	bubble_game_start((const struct c64_state *)state);
	for (; t < 12000 && !bubble_game_lost(); t++) bubble_game_play(false, false, false, false);
	printf("untouched, the lives are gone after %d frames\n", t);
	expect("then it's over", bubble_game_lost(), 1);
	bubble_game_start((const struct c64_state *)state);
	for (t = 0; t < 10000 && !bubble_game_idle(); t++) bubble_game_play(false, t == 400, false, false);
	printf("a button at frame 400: nobody plays at %d\n", t);
	expect("a minute later", t > 3390 && t < 3410, true);
	return 0;
}
