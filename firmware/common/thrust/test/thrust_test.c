/* make check: the C64's picture and $D01F on random screens against a plain, dot by dot VIC-II; what isn't the game
   must be refused; the game (if there is one) must boot and be played. PPM=dir: pictures as the beam draws them */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c64pic.h"
#include "thrust_boot.h"
#include "thrust_game.h"

#define PHASE (-1.2f)

static uint8_t d64[300000], roms[C64_ROMS_SIZE];
static _Alignas(8) uint8_t state[THRUST_STATE_SIZE];
static int writes;
static struct c64pic_tables tables;
static uint32_t pic[C64PIC_H][C64PIC_STEPS / 32];
static unsigned frame;
static int lines;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; writes++; }

static void expect(const char *what, int got, int want)
{
	printf("%-60s %s\n", what, got == want ? "ok" : "WRONG");
	if (got != want) exit(1);
}

/* ---- a plain VIC-II: one dot at a time, no regard for speed */

static const uint8_t *ram;
static uint8_t touched;       /* what $D01F has to be */
static int wrong;

static int plain_ground(int x, int y, bool *fore)      /* x, y in the 320 x 200; its colour */
{
	const int d011 = c64_vic(0x11), d016 = c64_vic(0x16), d018 = c64_vic(0x18), bank = (3 - c64_vic_bank()) * 0x4000;
	const int sx = x - (d016 & 7), sy = y + 3 - (d011 & 7), mode = (d011 >> 5 & 3) | (d016 >> 4 & 1) << 2;   /* 1 bitmap, 2 extended, 4 multicolour */

	*fore = false;
	const bool black = mode & 2 && mode & 5;
	if (sx < 0 || sy < 0 || sy > 199) return black ? 0 : c64_vic(0x21) & 15;
	const int at = sy / 8 * 40 + sx / 8, ch = ram[bank + (d018 >> 4) * 1024 + at], colour = c64_colours()[at] & 15;
	const int dot = 7 - sx % 8, pair = (7 - sx % 8) & 6;
	int p;

	if (mode & 1) p = ram[bank + (d018 >> 3 & 1) * 8192 + at * 8 + sy % 8];
	else p = ram[bank + (d018 >> 1 & 7) * 2048 + (mode & 2 ? ch % 64 : ch) * 8 + sy % 8];
	const bool in_pairs = mode & 4 && (mode & 1 || colour >= 8);
	const int two = p >> pair & 3, one = p >> dot & 1;
	*fore = in_pairs ? two >= 2 : one;
	if (black) return 0;
	if (mode & 1) return in_pairs ? (int[]){c64_vic(0x21) & 15, ch >> 4, ch & 15, colour}[two] : one ? ch >> 4 : ch & 15;
	if (in_pairs) return (int[]){c64_vic(0x21) & 15, c64_vic(0x22) & 15, c64_vic(0x23) & 15, colour - 8}[two];
	return one ? colour : c64_vic(0x21 + (mode & 2 ? ch >> 6 : 0)) & 15;
}

static int plain_sprite(int n, int x)                   /* 0: transparent, or its colour + 1 */
{
	const int row = c64_sprite(n), bank = (3 - c64_vic_bank()) * 0x4000;
	const int at = c64_vic(2 * n) + 256 * (c64_vic(0x10) >> n & 1) - 24;
	int q = x - at;

	if (row < 0 || q < 0) return 0;
	if (c64_vic(0x1d) >> n & 1) q /= 2;
	if (q > 23) return 0;
	const uint8_t *d = ram + bank + ram[bank + (c64_vic(0x18) >> 4) * 1024 + 1016 + n] * 64 + row * 3;
	if (!(c64_vic(0x1c) >> n & 1)) return d[q / 8] >> (7 - q % 8) & 1 ? (c64_vic(0x27 + n) & 15) + 1 : 0;
	const int two = d[q / 8] >> (6 - (q % 8 & 6)) & 3;
	return two ? (c64_vic(two == 1 ? 0x25 : two == 2 ? 0x27 + n : 0x26) & 15) + 1 : 0;
}

static void plain_line(int line)
{
	const int y = line - C64PIC_TOP;
	uint8_t dots[C64PIC_DOTS];

	if (y < 0 || y >= C64PIC_H) return;
	c64pic_dots(ram, y, dots);
	for (int x = 0; x < C64PIC_W; x++) {
		const int d011 = c64_vic(0x11), d016 = c64_vic(0x16);
		bool fore;
		int c = plain_ground(x, y, &fore), top = -1;

		for (int n = 7; n >= 0; n--) if (plain_sprite(n, x)) {
			top = n;
			if (fore && d011 & 0x10) touched |= (uint8_t)(1 << n);
		}
		if (top >= 0 && !(fore && c64_vic(0x1b) >> top & 1)) c = plain_sprite(top, x) - 1;
		if (!(d011 & 0x10) || (!(d011 & 8) && (y < 4 || y > 195)) || (!(d016 & 8) && (x < 7 || x > 310))) c = 0;
		if (c != dots[x] && wrong++ < 5) printf("line %d dot %d: %d, not %d (d011 %02x d016 %02x)\n", y, x, dots[x], c, d011, d016);
	}
}

static uint32_t rnd(void) { static uint32_t s = 1; s ^= s << 13; s ^= s >> 17; return s ^= s << 5; }

static void random_screens(void)
{
	/* ORA what is in $02 with $D01F, for ever; the border off sprites' x: only on the screen, where the picture is */
	static const uint8_t code[] = {0x78, 0xad, 0x1f, 0xd0, 0x05, 0x02, 0x85, 0x02, 0x4c, 0x01, 0x03};
	int misses = 0, hits = 0;

	for (int i = 0; i < 400; i++) {
		struct c64_state st = {.pc = 0x0300, .sp = 0xff, .p = 0x24, .line = 0};
		uint8_t *m = c64_reset();

		memcpy(st.magic, "C64GAME2", 8);
		for (int k = 0x0400; k < 0x10000; k++) m[k] = rnd() & rnd() & (i & 1 ? 0xff : rnd());
		memcpy(m + 0x0300, code, sizeof code);
		m[2] = 0;
		m[1] = 0x35;
		for (int k = 0; k < 0x30; k++) st.vic[k] = (uint8_t)rnd();
		for (int k = 0; k < 0x400; k++) st.colour[k] = rnd() & 15;
		for (int n = 0; n < 8; n++) {   /* sprites wholly on the screen: beside it nothing is compared */
			const int x = 24 + (int)(rnd() % 272), y = 51 + (int)(rnd() % 157);
			st.vic[2 * n] = (uint8_t)x;
			st.vic[0x10] = (uint8_t)((st.vic[0x10] & ~(1 << n)) | (x >> 8) << n);
			st.vic[2 * n + 1] = (uint8_t)y;
		}
		if (i % 8) st.vic[0x11] |= 0x10;
		if (i % 3) st.vic[0x15] &= (uint8_t)rnd();
		st.vic[0x1a] = 0;
		st.cia[1].pra = (uint8_t)(rnd() & 3);
		st.cia[1].ddra = 0x3f;
		ram = m;
		touched = 0;
		c64_on_line(plain_line);
		c64_game_ground();
		if (!c64_game_start(&st)) exit(1);
		c64_game_frame(0);
		c64_on_line(NULL);
		c64_game_frame(0);              /* (it reads the last lines' in here) */
		if (m[2] != touched && misses++ < 5) printf("screen %d: $D01F %02x, not %02x (d011 %02x d016 %02x)\n", i, m[2], touched, st.vic[0x11], st.vic[0x16]);
		hits += touched != 0;
	}
	expect("400 random screens: every dot", wrong, 0);
	expect("  and which sprites touch the background", misses, 0);
	expect("  (some do)", hits > 100, 1);
}

/* Each step on its own: the dot at its middle, by the light where the beam is. And no lit dot gets lost */
static void random_lines(void)
{
	static uint8_t dots[C64PIC_W];
	int bad = 0, lost = 0;

	c64pic_init(&tables, PHASE);
	for (int i = 0; i < 3000; i++) {
		uint32_t bits[C64PIC_STEPS / 32];
		uint8_t c = 0;
		const unsigned len = 1u << rnd() % 8;

		for (int x = 0; x < C64PIC_W; x++) {
			if (rnd() % len == 0) c = rnd() & 1 ? 0 : rnd() & 15;
			dots[x] = c;
		}
		c64pic_line(&tables, dots, i, 5, bits);
		for (int k = 0; k < C64PIC_STEPS; k++) {
			const double x = (1 - cos((k + 0.5 + (double)PHASE * C64PIC_STEPS / 360.0) * 2 * M_PI / C64PIC_STEPS)) * 160;
			const int on = bits[k / 32] >> (k % 32) & 1, d = (int)x;

			if (x - floor(x) < 0.01 || x - floor(x) > 0.99) continue;   /* at a dot's edge: either way */
			const int want = tables.lit[((unsigned)i * 3 + 5) & 7][dots[d]][k / 32] >> (k % 32) & 1;
			/* more than wanted: only for a dot of its own beside it */
			const int lone = (d > 0 && dots[d - 1] && dots[d - 1] != dots[d]) || (d < 319 && dots[d + 1] && dots[d + 1] != dots[d]);
			if (on != want && !(on && lone) && bad++ < 5) printf("line %d step %d: not %d\n", i, k, want);
		}
	}
	expect("3000 random lines: every step", bad, 0);
	for (int x = 0; x < C64PIC_W; x++) {
		int n = 0;
		memset(dots, 0, sizeof dots);
		dots[x] = 1;
		for (int f = 0; f < 8; f++) {
			uint32_t bits[C64PIC_STEPS / 32];
			c64pic_line(&tables, dots, 0, (unsigned)f, bits);
			for (int w = 0; w < C64PIC_STEPS / 32; w++) n += __builtin_popcount(bits[w]);
		}
		lost += !n;
	}
	expect("  no single dot gets lost", lost, 0);
}

/* ---- the game */

static void line(int l)
{
	uint8_t dots[C64PIC_DOTS];
	const int y = l - C64PIC_TOP;

	if (y < 0 || y >= C64PIC_H) return;
	c64pic_dots(thrust_game_ram(), y, dots);
	c64pic_line(&tables, dots, y, frame, pic[y]);
	lines++;
}

static float glow[600][900];

static void look(void)                                    /* a frame's light on the screen */
{
	for (int y = 0; y < C64PIC_H; y++)
		for (int k = 0; k < C64PIC_STEPS; k++) {
			if (!(pic[y][k / 32] >> (k % 32) & 1)) continue;
			for (int s = 0; s < 4; s++) {
				const float a = ((float)k + ((float)s + 0.5f) / 4.0f + PHASE * C64PIC_STEPS / 360.0f) * 6.2831853f / C64PIC_STEPS;
				const float px = 449.5f - 440.0f * cosf(a), py = 299.5f - 293.0f * (1.0f - (2.0f * (float)y + 1.0f) / C64PIC_H + 2.0f * 0.392699f / C64PIC_H * sinf(a));
				/* a spot 0.3 % of the picture's width across, as bright per way as where the beam is fastest */
				for (int dy = -2; dy <= 2; dy++)
					for (int dx = -2; dx <= 2; dx++) {
						const float ex = floorf(px) + (float)dx + 0.5f - px, ey = floorf(py) + (float)dy + 0.5f - py;
						const int gx = (int)px + dx, gy = (int)py + dy;
						if (gx >= 0 && gx < 900 && gy >= 0 && gy < 600) glow[gy][gx] += 0.06f * expf(-(ex * ex + ey * ey) / 1.6f);
					}
			}
		}
}

static void ppm(const char *dir, int i)
{
	char name[300];

	snprintf(name, sizeof name, "%s/%05d.ppm", dir, i);
	FILE *f = fopen(name, "wb");
	if (!f) return;
	fprintf(f, "P6 900 600 255\n");
	for (int y = 0; y < 600; y++)
		for (int x = 0; x < 900; x++) {
			const float v = 1.0f - expf(-1.2f * glow[y][x]);
			fputc((int)(90 * v), f);
			fputc((int)(255 * v), f);
			fputc((int)(130 * v), f);
		}
	fclose(f);
	memset(glow, 0, sizeof glow);
}

static bool run(int frames, struct thrust_keys k, const char *dir, int *at)
{
	for (int i = 0; i < frames; i++) {
		lines = 0;
		if (!thrust_game_frame(k)) return false;
		frame++;
		if (lines != C64PIC_H) { printf("%d lines\n", lines); return false; }
		(*at)++;
		if (dir && *at % 50 >= 42) look();
		if (dir && *at % 50 == 49) ppm(dir, *at);
	}
	return true;
}

static size_t load(const char *name, uint8_t *to, size_t max)
{
	FILE *f = name && *name ? fopen(name, "rb") : NULL;

	if (!f) return 0;
	const size_t n = fread(to, 1, max, f);
	fclose(f);
	return n;
}

int main(int argc, char **argv)
{
	const char *dir = getenv("PPM") && *getenv("PPM") ? getenv("PPM") : NULL;
	int at = 0;

	random_screens();
	random_lines();
	const bool have = argc > 3 && load(argv[2], roms, 0x2000) == 0x2000 && load(argv[3], roms + 0x2000, 0x2000) == 0x2000;
	const size_t len = have ? load(argv[1], d64, sizeof d64) : 0;
	if (!len) {
		printf("no disk image or no ROMs: the game not tried (make check D64=game.d64)\n");
		return 0;
	}
	expect("not a disk image", thrust_boot(d64, 1000, roms, state), THRUST_NO_IMAGE);
	expect("the disk", thrust_boot(d64, len, roms, state), THRUST_OK);

	expect("its title", thrust_game_start((const struct c64_state *)(const void *)state, line), 1);
	expect("  runs for a minute", run(3000, (struct thrust_keys){0}, NULL, &at), 1);
	expect("  by itself", thrust_game_title(), 1);
	int wait = 0;
	while (wait < 200 && thrust_game_title() && run(1, (struct thrust_keys){.start = wait < 2}, NULL, &at)) wait++;
	printf("space starts a game after %d frames\n", wait);
	expect("space", thrust_game_title(), 0);
	at = 0;
	/* Nothing pressed: it falls on the fuel tank three times, and that is the end */
	int fell = 0;
	while (fell < 6000 && !thrust_game_title()) { if (!run(1, (struct thrust_keys){0}, dir, &at)) break; fell++; }
	printf("left alone the game was over after %.1f s\n", (double)fell / 50.0);
	expect("  its ships all lost", thrust_game_title(), 1);

	int games = 0;
	writes = 0;
	struct thrust_keys k = {0};
	for (int i = 0; i < 30000; i++) {
		if (i % 12 == 0) {
			const uint32_t r = rnd();
			k = (struct thrust_keys){.left = !(r & 7), .right = !(r >> 3 & 7), .thrust = !(r >> 6 & 3), .fire = r >> 8 & 1, .shield = !(r >> 9 & 7), .start = r >> 12 & 1};
		}
		const bool was = thrust_game_title();
		if (!run(1, k, NULL, &at)) { printf("stopped at $%04x\n", c64_pc()); return 1; }
		games += was && !thrust_game_title();
	}
	printf("10 minutes of random play: %d games, %d SID writes\n", games, writes);
	/* Without $D01F the rock does the ship no harm, and hardly a game ends */
	expect("  the rock ends them, and it goes on", games > 3 && writes > 10000, 1);
	return 0;
}
