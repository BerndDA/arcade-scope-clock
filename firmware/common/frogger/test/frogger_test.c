/* make check: what isn't the game must be refused, the game (if there is one) must boot and be played.
   SVG=dir: pictures of the demo, every 5 s, as the beam draws them */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frogger_boot.h"
#include "frogger_game.h"
#include "frogger_mem.h"

static uint8_t d64[300000], roms[C64_ROMS_SIZE];
static _Alignas(8) uint8_t state[FROGGER_STATE_SIZE];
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

static size_t load(const char *name, uint8_t *to, size_t max)
{
	FILE *f = name[0] ? fopen(name, "rb") : NULL;

	if (!f) return 0;
	const size_t n = fread(to, 1, max, f);
	fclose(f);
	return n;
}

/* Everything the game shows is something the picture knows */
static void known(const uint8_t *mem)
{
	static const uint8_t things[] = {FR_BLANK, FR_LOG_LEFT, FR_LOG, FR_LOG_RIGHT, FR_TURTLE, FR_TURTLE_2, FR_TRUCK, FR_TRUCK_2, FR_RACER,
	                                 FR_RACER_2, FR_CAR, FR_CAR_2, FR_DIGGER, FR_DIGGER_2};
	static const uint8_t rows[] = {5, 7, 9, 11, 15, 17, 19, 21};
	static bool told[2][256];

	if (!frogger_in_play(mem)) return;
	for (int r = 0; r < 8; r++) for (int c = 0; c < 40; c++) {
		uint8_t ch = mem[FR_SCREEN + 40 * rows[r] + c];

		if (ch >= 0xc0) ch &= 0x7f;
		if (memchr(things, ch, sizeof things) || (ch >= FR_CROC && ch <= FR_CROC_END + 2) || told[0][ch]) continue;
		told[0][ch] = true;
		printf("  not drawn: character $%02x in row %d\n", ch, rows[r]);
	}
	for (int i = 0; i < 8; i++) {
		const uint8_t p = mem[FR_POINTERS + i];

		if (!(c64_vic(0x15) >> i & 1) || (p >= FR_HOME && p <= FR_SKULL) || (p >= FR_JAWS && p <= FR_JAWS_END) || p == FR_FLY || p == FR_200 || (p >= 0x30 && p < 0x38) || told[1][p]) continue;
		told[1][p] = true;
		printf("  not drawn: sprite %d, picture $%02x\n", i, p);
	}
}

int main(int argc, char **argv)
{
	static struct scope_dl dl;
	const char *dir = getenv("SVG");

	expect("no ROMs", frogger_boot(d64, 174848, roms, state), FROGGER_NO_ROMS);
	expect("not a state", frogger_game_start((const struct c64_state *)state), false);

	const size_t len = argc > 3 ? load(argv[1], d64, sizeof d64) : 0;
	if (!len) { printf("no disk image (D64=): the game itself not tried\n"); return 0; }
	if (load(argv[2], roms, 0x2000) != 0x2000 || load(argv[3], roms + 0x2000, 0x2000) != 0x2000) { printf("no C64 ROMs (ROMS=)\n"); return 1; }
	expect("an empty file", frogger_boot(d64, 0, roms, state), FROGGER_NO_IMAGE);
	expect("the game: to its playfield", frogger_boot(d64, len, roms, state), FROGGER_OK);

	/* Ten minutes of the demo, at each tube's gain, and on a scope */
	for (int tube = 0; tube < 3; tube++) {
		int most = 0, sum = 0, n = 0, homes = 0, lost = 0;

		srand((unsigned)tube + 1);
		expect("its state", frogger_game_start((const struct c64_state *)state), true);
		writes = 0;
		const uint8_t *ram = frogger_game_ram();
		for (int i = 0; i < 30000; i++) {
			if (!frogger_game_demo((uint32_t)rand())) expect("it runs on", 0, 1);
			known(ram);
			scope_dl_round(&dl, tube == 2 ? 0.0f : SCOPE_TUBE_R);
			scope_dl_box(&dl, tube == 2 ? SCOPE_SCREEN_X : 0.0f, tube == 2 ? SCOPE_SCREEN_Y : 0.0f);
			scope_dl_gain(&dl, tube ? SCOPE_DG7_74A_GAIN_X : 1.0f, tube ? SCOPE_DG7_74A_GAIN_Y : 1.0f);
			scope_dl_begin(&dl, 0.0f, 0.0f);
			frogger_game_draw(&dl, i & 1, "PRESS A");
			const int o = orbits(&dl);
			if (o > most) most = o;
			sum += o;
			n++;
			if (dl.dropped) expect("all shapes fit", 0, 1);
			if (dir && *dir && tube && i % 250 == 120) svg(&dl, dir, i);
		}
		homes = frogger_game_homes();
		lost = frogger_game_lost();
		printf("%s, 10 min of the demo: %d orbits, at most %d; %d frogs home, %d games over; %d SID writes\n",
		       tube == 2 ? "a scope" : tube ? "DG7-74A" : "DG7-32", sum / n, most, homes, lost, writes);
		expect("it plays", homes > 10 && writes > 3000 && most <= SCOPE_ORBITS_PER_FRAME, 1);
	}

	int t = 0;
	frogger_game_start((const struct c64_state *)state);
	for (; t < 12000 && !frogger_game_lost(); t++) frogger_game_play(false, false, false, false);
	printf("untouched, the lives are gone after %d frames\n", t);
	expect("then it's over", frogger_game_lost(), 1);
	frogger_game_start((const struct c64_state *)state);
	for (t = 0; t < 10000 && !frogger_game_idle(); t++) frogger_game_play(t == 400, false, false, false);
	printf("a button at frame 400: nobody plays at %d\n", t);
	expect("a minute later", t > 3390 && t < 3410, true);
	return 0;
}
