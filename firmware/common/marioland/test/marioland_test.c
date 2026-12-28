/*
 * Super Mario Land's picture on the host.
 *   marioland_test ROM             plays into each level (it is put there through the game's memory) and counts
 *   marioland_test ROM OUT LEVEL FRAME ...   LEVEL 0 to 11, -1: the title. OUT-FRAME.json: the orbits, OUT-FRAME.pgm:
 *                                  the Game Boy's own picture (test/still.js draws both)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../gameboy/gameboy.c"
#include "../marioland.h"

static uint64_t mem[0x10000 / 8];
static struct scope_dl dl;
static bool on_scope;                /* SCREEN SCOPE, 10 x 8 cm, instead of the round tube; SCOPE=1 for a still */
static uint8_t screen[GAMEBOY_H][GAMEBOY_W], rom_data[0x20000];
static void line(const uint8_t *s, int y) { memcpy(screen[y], s, GAMEBOY_W); }

static void put(const char *out, int f)
{
	char name[300];
	snprintf(name, sizeof name, "%s-%d.json", out, f);
	FILE *o = fopen(name, "w");
	fprintf(o, "[");
	for (int i = 0; i < dl.n; i++) {
		const struct scope_orbit *q = &dl.items[i];
		fprintf(o, "%s[%d,%d,%d,%d,%d,%d,%d,%d]", i ? "," : "", q->sx, q->sy, SCOPE_POS(q->px), SCOPE_POS(q->py), SCOPE_MUX_SEL(q->mux), q->mask, q->orbits, q->every);
	}
	fprintf(o, "]\n");
	fclose(o);
	snprintf(name, sizeof name, "%s-%d.pgm", out, f);
	o = fopen(name, "wb");
	fprintf(o, "P5 160 144 255\n");
	for (int i = 0; i < GAMEBOY_W * GAMEBOY_H; i++) fputc(255 - 85 * (&screen[0][0])[i], o);
	fclose(o);
}

/* A level's first frames, with a player who runs to the right and jumps; high: he is carried along up there, to see
 * more of it than he would live to */
static int run(uint32_t size, int level, int frames, bool high, const char *out, int argc, char **argv)
{
	static const uint8_t name[12] = {0x11, 0x12, 0x13, 0x21, 0x22, 0x23, 0x31, 0x32, 0x33, 0x41, 0x42, 0x43};
	int most = 0, dropped = 0;
	long sum = 0, n = 0;

	if (!marioland_is(rom_data, size) || gameboy_init(mem, sizeof mem, rom_data, size, line)) { printf("not the game\n"); exit(1); }
	if (gameboy_used() + marioland_size() > sizeof mem) { printf("no room\n"); exit(1); }
	marioland_start((uint8_t *)mem + gameboy_used());
	for (int f = 1; f <= frames; f++) {
		uint8_t b = 0;
		if (level >= 0 && f >= 196 && f < 206) {
			gb->hram_io[0xB4] = name[level];
			gb->hram_io[0xE4] = (uint8_t)level;
			b = f > 200 ? GAMEBOY_START : 0;
		}
		if (f > 420) {
			b = (uint8_t)(GAMEBOY_RIGHT | (f % 70 < 22 ? GAMEBOY_A : 0) | (f % 40 < 4 ? GAMEBOY_B : 0));
			if (high && gb->hram_io[0xB3] == 0) gb->wram[0x201] = (uint8_t)(0x40 + f / 40 % 3 * 8);
			if (high) gb->wram[0xD3] = 0x20;
		}
		gameboy_buttons(b);
		marioland_before();
		if (!gameboy_frame(out != NULL)) { printf("the game crashed\n"); exit(1); }
		scope_dl_begin(&dl, 0.0f, 0.0f);
		if (on_scope) {
			scope_dl_round(&dl, 0.0f);
			scope_dl_box(&dl, SCOPE_SCREEN_X, SCOPE_SCREEN_Y);
			scope_dl_gain(&dl, SCOPE_FIT_GAIN, SCOPE_FIT_GAIN);
		} else {
			scope_dl_round(&dl, SCOPE_TUBE_R);
			scope_dl_box(&dl, 0.0f, 0.0f);
			scope_dl_gain(&dl, SCOPE_DG7_74A_GAIN_X, SCOPE_DG7_74A_GAIN_Y);
		}
		marioland_draw(&dl);
		for (int i = 0; i < argc; i++) if (atoi(argv[i]) == f) put(out, f);
		if (getenv("LOG") && f % 20 == 0) { printf("%d:", f); for (int i = 0; i < 40; i++) if (gb->oam[4 * i] && gb->oam[4 * i] < 160 && (i < 3 || i > 6)) printf(" %02x", gb->oam[4 * i + 2]); printf("\n"); }
		if (f <= 420 && level >= 0) continue;
		const int o = scope_dl_orbits(&dl);
		sum += o;
		n++;
		if (o > most) most = o;
		if (dl.dropped) dropped++;
	}
	printf("level %2d: %3ld orbits on average, %3d at most%s\n", level, n ? sum / n : 0, most, dropped ? "; SHAPES DROPPED" : "");
	return most > SCOPE_ORBITS_PER_FRAME || dropped;
}

int main(int argc, char **argv)
{
	if (argc < 2) { printf("your own ROM: make check ROM=game.gb\n"); return 0; }
	FILE *f = fopen(argv[1], "rb");
	if (!f) { perror(argv[1]); return 1; }
	const uint32_t size = (uint32_t)fread(rom_data, 1, sizeof rom_data, f);
	fclose(f);
	on_scope = getenv("SCOPE") != NULL;
	if (argc > 4) {
		int last = 0;
		for (int i = 4; i < argc; i++) if (atoi(argv[i]) > last) last = atoi(argv[i]);
		return run(size, atoi(argv[3]), last, getenv("HIGH") != NULL, argv[2], argc - 4, argv + 4);
	}
	int bad = 0;
	for (int k = 0; k < 2; k++) {
		on_scope = k;
		printf(k ? "on a scope\n" : "on the tube\n");
		for (int l = -1; l < 12; l++) bad += run(size, l, 3000, true, NULL, 0, NULL);
	}
	printf(bad ? "%d too much\n" : "marioland: ok\n", bad);
	return bad != 0;
}
