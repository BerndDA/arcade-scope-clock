/* The Game Boy's picture as lines for the beam, see gameboy.h */
#include "gameboy.h"

#include <math.h>
#include <string.h>

#define WORDS (GBR_STEPS / 32)

static float angle(int k, float phase)
{
	return ((float)k + 0.5f) * (6.2831853f / (float)GBR_STEPS) + phase * (6.2831853f / 360.0f);
}

int gbr_pixel(int k, float phase)
{
	const int x = (int)((1.0f - cosf(angle(k, phase))) * 0.5f * (float)GAMEBOY_W);
	return x < 0 ? 0 : x >= GAMEBOY_W ? GAMEBOY_W - 1 : x;
}

int gbr_shades_lit(int k, float phase, int p)
{
	/* The light of the shades, the phosphor's: (1 - s / 3) ^ 1.6, as play.js's --gamma */
	static const float level[3] = {1.0f, 0.5227f, 0.1724f};
	static const uint8_t order[8] = {0, 4, 2, 6, 1, 5, 3, 7};
	const float light = fabsf(sinf(angle(k, phase)));   /* less where the beam is slow */
	float th = (float)k * 0.61803399f + (float)order[p] / 8.0f;   /* golden section: even for every grey */
	int n = 0;

	th -= floorf(th);
	while (n < 3 && level[n] * light > th) n++;
	return n;
}

void gbr_init(struct gbr_tables *t, float phase)
{
	memset(t, 0, sizeof *t);
	for (int x = 0; x < GAMEBOY_W; x++) t->rise[x] = t->fall[x] = GBR_STEPS;   /* never */
	int was = gbr_pixel(0, phase);
	t->x0 = (uint8_t)was;
	for (int k = 0; k < GBR_STEPS; k++) {
		const int x = gbr_pixel(k, phase);
		for (; was < x; was++) t->rise[was + 1] = (uint16_t)k;
		for (; was > x; was--) t->fall[was] = (uint16_t)k;
		for (int p = 0; p < 8; p++)
			for (int s = gbr_shades_lit(k, phase, p) - 1; s >= 0; s--) t->lit[p][s][k / 32] |= 1u << (k % 32);
	}
}

/* Where the shade changes, its two bits flip at the two steps the beam crosses that place; then each bit's flips
 * run on to the next one (a prefix XOR), and the masks of the shades do the rest: 32 steps at a time */
void gbr_line(const struct gbr_tables *t, const uint8_t *shades, int line, unsigned frame, uint32_t *bits)
{
	const uint32_t (*lit)[WORDS] = t->lit[((unsigned)line * 3u + frame) & 7u];
	uint32_t flip[2][WORDS + 1] = {{0}};
	uint32_t was = shades[0], same = was * 0x01010101u;

	for (int x = 0; x < GAMEBOY_W; x += 4) {
		uint32_t four;
		memcpy(&four, shades + x, 4);
		if (four == same) continue;
		for (int i = x; i < x + 4; i++) {
			const uint32_t d = shades[i] ^ was;
			if (!d) continue;
			was ^= d;
			const uint32_t r = t->rise[i], f = t->fall[i];
			flip[0][r / 32] ^= (d & 1u) << (r % 32);
			flip[1][r / 32] ^= (d >> 1) << (r % 32);
			flip[0][f / 32] ^= (d & 1u) << (f % 32);
			flip[1][f / 32] ^= (d >> 1) << (f % 32);
		}
		same = was * 0x01010101u;
	}
	uint32_t c0 = 0u - (shades[t->x0] & 1u), c1 = 0u - (uint32_t)(shades[t->x0] >> 1);
	for (int w = 0; w < WORDS; w++) {
		uint32_t a = flip[0][w], b = flip[1][w];
		a ^= a << 1; a ^= a << 2; a ^= a << 4; a ^= a << 8; a ^= a << 16;
		b ^= b << 1; b ^= b << 2; b ^= b << 4; b ^= b << 8; b ^= b << 16;
		a ^= c0;
		b ^= c1;
		c0 = 0u - (a >> 31);
		c1 = 0u - (b >> 31);
		bits[w] = (~b & ((~a & lit[0][w]) | (a & lit[1][w]))) | (b & ~a & lit[2][w]);
	}
}
