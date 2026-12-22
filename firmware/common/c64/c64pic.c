/* See c64pic.h */
#include "c64pic.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "c64.h"

/* Where the code of a line runs from: a platform with its code in slow memory may put it elsewhere */
#ifndef C64PIC_RAM
#define C64PIC_RAM
#endif

#define WORDS (C64PIC_STEPS / 32)
#define TAU 6.2831853f

/* The light of a colour: its luminance on a PAL C64 (nine levels), the dark ones lifted so they can be seen */
static const float light_of[16] = {
	0.0f, 1.0f, 0.38f, 0.68f, 0.45f, 0.55f, 0.30f, 0.80f, 0.45f, 0.30f, 0.55f, 0.38f, 0.50f, 0.80f, 0.50f, 0.68f,
};

/* The steps whose middle is between the angles a and b of the turn, given from the left end of the beam's way */
static void steps(uint16_t to[2], float a, float b, float off)
{
	int first = (int)ceilf(a * ((float)C64PIC_STEPS / TAU) - off - 0.5f);
	int end = (int)ceilf(b * ((float)C64PIC_STEPS / TAU) - off - 0.5f);

	if (first < 0) { first += C64PIC_STEPS; end += C64PIC_STEPS; }
	to[0] = (uint16_t)first;
	to[1] = (uint16_t)end;
}

void c64pic_init(struct c64pic_tables *t, float phase)
{
	static const uint8_t order[8] = {0, 4, 2, 6, 1, 5, 3, 7};
	const float off = phase * ((float)C64PIC_STEPS / 360.0f);
	float a = 0.0f;

	memset(t, 0, sizeof *t);
	for (int k = 0; k < C64PIC_STEPS; k++) {
		const float s = fabsf(sinf(((float)k + 0.5f + off) * (TAU / (float)C64PIC_STEPS)));   /* less where the beam is slow */
		for (int p = 0; p < 8; p++) {
			float th = (float)k * 0.61803399f + (float)order[p] / 8.0f;
			th -= floorf(th);
			for (int c = 1; c < 16; c++) if (light_of[c] * s > th) t->lit[p][c][k / 32] |= 1u << (k % 32);
		}
	}
	for (int x = 0; x < C64PIC_W; x++) {
		const float b = acosf(fmaxf(-1.0f, 1.0f - 2.0f * (float)(x + 1) / (float)C64PIC_W));
		steps(t->right[x], a, b, off);
		steps(t->left[x], TAU - b, TAU - a, off);
		a = b;
	}
}

/* Four dots of a character's row as a mask, the first in the lowest byte (little endian, as the beam's bits) */
static const uint32_t four_dots[16] = {
	0x00000000, 0xff000000, 0x00ff0000, 0xffff0000, 0x0000ff00, 0xff00ff00, 0x00ffff00, 0xffffff00,
	0x000000ff, 0xff0000ff, 0x00ff00ff, 0xffff00ff, 0x0000ffff, 0xff00ffff, 0x00ffffff, 0xffffffff,
};

static inline void eight(uint8_t *to, uint8_t p, uint8_t on, uint8_t off)
{
	const uint32_t a = off * 0x01010101u, d = a ^ on * 0x01010101u;
	const uint32_t both[2] = {a ^ (d & four_dots[p >> 4]), a ^ (d & four_dots[p & 15])};

	memcpy(to, both, 8);
}

/* The characters or the bitmap, and where it is in front of sprites */
C64PIC_RAM static void ground(const uint8_t *bank, int row, uint8_t *dots, uint8_t *front, bool fronts)
{
	const uint8_t d011 = c64_vic(0x11), d016 = c64_vic(0x16), d018 = c64_vic(0x18), back = c64_vic(0x21) & 15;
	const uint8_t *screen = bank + ((d018 & 0xf0) << 6) + row / 8 * 40, *colours = c64_colours() + row / 8 * 40;
	const uint8_t *shapes = bank + ((d018 & (d011 & 0x20 ? 0x08 : 0x0e)) << 10) + (row & 7);
	const uint8_t *map = shapes + row / 8 * 320;
	const bool bitmap = d011 & 0x20, ext = d011 & 0x40, multi = d016 & 0x10;
	const bool black = ext && (bitmap || multi);   /* the invalid modes: only what is in front counts */
	uint8_t *to = dots + (d016 & 7);

	const int shift = d016 & 7;
	const uint8_t c1 = c64_vic(0x22) & 15, c2 = c64_vic(0x23) & 15;

	for (int x = 0; x < 40; x++, to += 8) {
		const uint8_t ch = screen[x];
		const uint8_t p = bitmap ? map[8 * x] : shapes[8 * (ext ? ch & 63 : ch)];

		if (!p && !bitmap && !ext) continue;   /* most of it: the background, there already */
		const uint8_t colour = colours[x] & 15;
		const bool pairs = multi && (bitmap || colour & 8);

		if (fronts) {
			const unsigned f = (pairs ? (p & 0xaau) | (p & 0xaau) >> 1 : p) << (8 - shift);
			front[x] |= (uint8_t)(f >> 8);
			front[x + 1] |= (uint8_t)f;
		}
		if (black) memset(to, 0, 8);
		else if (pairs) {
			const uint8_t four[4] = {back, bitmap ? ch >> 4 : c1, bitmap ? ch & 15 : c2, bitmap ? colour : colour & 7};
			to[0] = to[1] = four[p >> 6];
			to[2] = to[3] = four[p >> 4 & 3];
			to[4] = to[5] = four[p >> 2 & 3];
			to[6] = to[7] = four[p & 3];
		} else if (bitmap) eight(to, p, ch >> 4, ch & 15);
		else eight(to, p, colour, ext ? c64_vic(0x21 + (ch >> 6)) & 15 : back);
	}
}

/* 0 in front; one behind the foreground still hides the ones after it */
C64PIC_RAM static void sprites(const uint8_t *bank, uint8_t *dots, const uint8_t *front)
{
	const uint8_t *ptrs = bank + ((c64_vic(0x18) & 0xf0) << 6) + 0x3f8;
	uint8_t taken[C64PIC_W / 8] = {0};

	for (int n = 0; n < 8; n++) {
		const int row = c64_sprite(n);
		if (row < 0) continue;
		const uint8_t *d = bank + ptrs[n] * 64 + row * 3;
		const uint32_t w = (uint32_t)d[0] << 16 | (uint32_t)d[1] << 8 | d[2];
		if (!w) continue;
		const int x0 = (c64_vic(2 * n) | (c64_vic(0x10) >> n & 1) << 8) - 24, wide = c64_vic(0x1d) >> n & 1;
		const bool pairs = c64_vic(0x1c) >> n & 1, behind = c64_vic(0x1b) >> n & 1;
		const uint8_t colour[4] = {0, c64_vic(0x25) & 15, c64_vic(0x27 + n) & 15, c64_vic(0x26) & 15};

		for (int i = 0; i < 24 << wide; i++) {
			const int x = x0 + i, q = i >> wide;
			const unsigned k = pairs ? w >> (22 - (q & ~1)) & 3 : (w >> (23 - q) & 1) << 1;
			if (!k || x < 0 || x >= C64PIC_W) continue;
			const uint8_t bit = (uint8_t)(0x80 >> (x & 7));
			if (taken[x / 8] & bit) continue;
			taken[x / 8] |= bit;
			if (!behind || !(front[x / 8] & bit)) dots[x] = colour[k];
		}
	}
}

C64PIC_RAM void c64pic_dots(const uint8_t *ram, int y, uint8_t dots[C64PIC_DOTS])
{
	const uint8_t d011 = c64_vic(0x11), d016 = c64_vic(0x16);
	const uint8_t *bank = ram + ((~c64_vic_bank() & 3) << 14);
	const int row = y + 3 - (d011 & 7);
	uint8_t front[C64PIC_W / 8 + 2] = {0};
	bool any = false, fronts = false;

	/* Closed: the border, black here, whatever its colour: a frame of light would only blind */
	if (!(d011 & 0x10) || (!(d011 & 8) && (y < 4 || y >= 196))) {
		memset(dots, 0, C64PIC_W);
		return;
	}
	memset(dots, d011 & 0x40 && (d011 & 0x20 || d016 & 0x10) ? 0 : c64_vic(0x21) & 15, C64PIC_DOTS);
	for (int n = 0; n < 8; n++) if (c64_sprite(n) >= 0) any = true, fronts |= c64_vic(0x1b) >> n & 1;
	if (row >= 0 && row < C64PIC_H) ground(bank, row, dots, front, fronts);
	if (any) sprites(bank, dots, front);
	if (!(d016 & 8)) {
		memset(dots, 0, 7);
		memset(dots + C64PIC_W - 9, 0, 9);
	}
}

/* Steps a .. b - 1, on past the turn's end */
static inline void light(uint32_t *bits, const uint32_t *lit, unsigned a, unsigned b)
{
	const unsigned last = (b - 1) / 32;
	unsigned w = a / 32;
	uint32_t m = ~0u << (a % 32);

	for (; w < last; w++, m = ~0u) bits[w % WORDS] |= lit[w % WORDS] & m;
	bits[w % WORDS] |= lit[w % WORDS] & m & ~0u >> (31 - (b - 1) % 32);
}

C64PIC_RAM void c64pic_line(const struct c64pic_tables *t, const uint8_t dots[C64PIC_W], int y, unsigned frame, uint32_t *bits)
{
	const uint32_t (*lit)[WORDS] = t->lit[((unsigned)y * 3u + frame) & 7u];

	memset(bits, 0, C64PIC_ROW);
	for (int x = 0; x < C64PIC_W;) {
		const uint8_t c = dots[x];
		const int from = x;
		uint32_t four;

		for (x++; x < C64PIC_W && (x & 3) && dots[x] == c; x++) {}
		if (!(x & 3)) {
			while (x < C64PIC_W && (memcpy(&four, dots + x, 4), four == c * 0x01010101u)) x += 4;
			while (x < C64PIC_W && dots[x] == c) x++;
		}
		if (!c) continue;
		const unsigned a = t->right[from][0], b = t->right[x - 1][1], back = t->left[x - 1][0], end = t->left[from][1];
		if (b > a) light(bits, lit[c], a, b);
		if (end > back) light(bits, lit[c], back, end);
		else if (b <= a) light(bits, lit[c], a, a + 1);   /* both ways' steps miss it: the next one, then */
	}
}
