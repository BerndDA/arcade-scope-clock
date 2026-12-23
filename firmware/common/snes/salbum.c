/* salbum.h */
#include "salbum.h"

#include <string.h>

#define HEAD 16u
#define SONG 960u
#define BLOCK 256u

static uint32_t u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t blocks(const uint8_t *a) { return u16(a + 12) | u16(a + 14) << 16; }

int salbum_songs(const uint8_t *a, size_t size)
{
	if (!a || size < HEAD || memcmp(a, "SNESALB1", 8)) return 0;
	const uint32_t n = u16(a + 8), at = blocks(a);
	return at < HEAD + n * SONG || at > size || (size - at) / BLOCK < u16(a + 10) ? 0 : (int)n;
}

const uint8_t *salbum_head(const uint8_t *a, int song) { return a + HEAD + (uint32_t)song * SONG; }

bool salbum_load(struct stune *s, const uint8_t *a, size_t size, int song, uint8_t *ram)
{
	if (song < 0 || song >= salbum_songs(a, size)) return false;
	const uint8_t *const p = a + HEAD + (uint32_t)song * SONG, *const from = a + blocks(a);
	for (uint32_t i = 0; i < 256; i++) {
		const uint32_t k = u16(p + 448 + 2 * i);
		if (k >= u16(a + 10)) return false;
		memcpy(ram + i * BLOCK, from + k * BLOCK, BLOCK);
	}
	stune_begin(s, p, p + 256, p + 384, ram);
	return true;
}
