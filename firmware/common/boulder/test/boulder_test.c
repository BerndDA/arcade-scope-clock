/* make check: what isn't the game must be refused, the game (if there is one) must boot and be played.
   SVG=dir: pictures of the demo, every 5 s, as the beam draws them */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "boulder_boot.h"
#include "boulder_game.h"
#include "boulder_mem.h"

static uint8_t d64[300000], roms[C64_ROMS_SIZE];
static _Alignas(8) uint8_t state[BOULDER_STATE_SIZE];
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

/* Every tile is something the picture knows */
static void known(const uint8_t *mem)
{
	static bool told[256];

	if (!boulder_in_cave(mem)) return;
	for (int i = 0; i < BD_W * BD_H; i++) {
		const uint8_t c = mem[BD_CAVE + i];

		if (c <= BD_EXIT || (c >= BD_STEEL && c <= BD_DIAMOND + 3) || (c >= BD_BANG && c <= BD_HATCH_END) || (c >= BD_BUTTERFLY && c <= BD_AMOEBA + 1) || told[c]) continue;
		told[c] = true;
		printf("  not drawn: tile $%02x in cave %c at %d, %d\n", c, 'A' + mem[BD_CAVE_NO] - 1, i % BD_W, i / BD_W);
	}
}

static struct scope_dl dl;
#define SCOPE_MOST 694       /* 45 Hz: more of the cave is seen there; only cave J needs it */
static int most, sum, count, most_scope;

/* which: a round screen at the DG7-32's gain, at the DG7-74A's, a scope */
static void picture(int which, bool demo)
{
	const bool wide = which == 0, scope = which == 2;

	known(boulder_game_ram());
	scope_dl_round(&dl, scope ? 0.0f : SCOPE_TUBE_R);
	scope_dl_box(&dl, scope ? SCOPE_SCREEN_X : 0.0f, scope ? SCOPE_SCREEN_Y : 0.0f);
	scope_dl_gain(&dl, wide ? 1.0f : SCOPE_DG7_74A_GAIN_X, wide ? 1.0f : SCOPE_DG7_74A_GAIN_Y);
	scope_dl_begin(&dl, 0.0f, 0.0f);
	boulder_game_draw(&dl, demo, "PRESS A");
	const int o = orbits(&dl);

	if (scope && o > most_scope) most_scope = o;
	if (!scope && o > most) most = o;
	sum += o;
	count++;
	if (dl.dropped) expect("all shapes fit", 0, 1);
}

int main(int argc, char **argv)
{
	const char *dir = getenv("SVG");
	const struct c64_state *st = (const struct c64_state *)state;

	expect("no ROMs", boulder_boot(d64, 174848, roms, state), BOULDER_NO_ROMS);
	expect("not a state", boulder_game_start(st), false);

	const size_t len = argc > 3 ? load(argv[1], d64, sizeof d64) : 0;
	if (!len) { printf("no disk image (D64=): the game itself not tried\n"); return 0; }
	if (load(argv[2], roms, 0x2000) != 0x2000 || load(argv[3], roms + 0x2000, 0x2000) != 0x2000) { printf("no C64 ROMs (ROMS=)\n"); return 1; }
	expect("an empty file", boulder_boot(d64, 0, roms, state), BOULDER_NO_IMAGE);
	expect("the game: to its title", boulder_boot(d64, len, roms, state), BOULDER_OK);

	/* Its demo: it knows its way out of cave A */
	boulder_game_start(st);
	uint8_t *ram = boulder_game_ram();
	int exits = 0;
	for (int i = 0; i < 6000; i++) {
		if (!boulder_game_demo()) expect("the demo runs on", 0, 1);
		picture(i % 3, true);
		if (dir && *dir && i % 250 == 120) svg(&dl, dir, i);
		if (boulder_in_cave(ram)) for (int k = 0; k < BD_W * BD_H; k++) exits += ram[BD_CAVE + k] == BD_EXIT;
	}
	expect("the demo opens the exit", exits > 0, 1);
	printf("the demo: %d orbits, at most %d; %d SID writes\n", sum / count, most, writes);
	expect("in time", most <= SCOPE_ORBITS_PER_FRAME && most_scope <= SCOPE_MOST, 1);

	/* All caves, zoomed in and out on the way, at the first and the last level, with random hands */
	for (int cave = 1; cave <= 16; cave++) {
		most = sum = count = most_scope = 0;
		for (int level = 0; level < 5; level += 4) {
			static const uint8_t way[] = {1, 2, 4, 8, 8, 2, 0};
			int j = 0, men = 0;

			srand((unsigned)cave);
			boulder_game_start(st);
			ram[BD_CAVE_NO] = (uint8_t)cave;
			ram[BD_LEVEL] = (uint8_t)level;
			for (int i = 0; i < 3000; i++) {
				if (i % 15 == 0) j = i < 300 ? 0 : way[rand() % 7];
				if (!boulder_game_play(j & 1, j & 2, j & 4, j & 8, i > 5 && i < 20, i == 2500)) expect("it runs on", 0, 1);
				if (i % 700 == 650) boulder_game_zoom();
				picture(level ? 2 : i & 1, false);
				if (dir && *dir && level == 0 && i % 700 == 600) svg(&dl, dir, 100000 + 10 * cave + i / 700);
				men |= 1 << (ram[BD_MEN] & 15);
			}
			if (!(men & 7)) expect("a life is lost", 0, 1);
		}
		printf("cave %c: %d orbits, at most %d, on a scope %d\n", 'A' + cave - 1, sum / count, most, most_scope);
		expect("in time", most <= SCOPE_ORBITS_PER_FRAME && most_scope <= SCOPE_MOST, 1);
	}
	for (int i = 0xa001; i < BD_OURS_WAS; i++) if (ram[i]) expect("the game leaves our memory alone", 0, 1);
	expect("the game leaves our memory alone", 1, 1);

	int t = 0;
	boulder_game_start(st);
	for (; t < 10000 && !boulder_game_idle(); t++) boulder_game_play(t == 400, false, false, false, false, false);
	expect("nobody plays, a minute later", t > 3390 && t < 3410, true);
	return 0;
}
