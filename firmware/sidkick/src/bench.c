/* bench.h */
#include "bench.h"

#include <string.h>

void bench_start(struct schip *c, uint8_t *ram)
{
	uint32_t r = 1;

	memset(ram, 0, 0x10000);
	schip_reset(c, ram);
	for (int i = 0; i < 256; i++) {         /* the directory at $0200: samples from $1000 on, of 32 blocks */
		const uint32_t at = 0x1000 + (uint32_t)(i & 15) * 288;
		ram[0x200 + 4 * i] = ram[0x202 + 4 * i] = (uint8_t)at;
		ram[0x201 + 4 * i] = ram[0x203 + 4 * i] = (uint8_t)(at >> 8);
	}
	for (uint32_t a = 0x1000; a < 0x1000 + 16 * 288; a++) {
		r = r * 1664525 + 1013904223;
		ram[a] = (uint8_t)(r >> 24);
		if ((a - 0x1000) % 9 == 0) ram[a] = (uint8_t)(0x90 | (r >> 20 & 0x0C) | ((a - 0x1000) % 288 == 279 ? 3 : 0));
	}
	static const uint8_t set[][2] = { { 0x6C, 0x1F }, { 0x0C, 0x60 }, { 0x1C, 0x60 }, { 0x2C, 0x30 }, { 0x3C, 0xD0 }, { 0x0D, 0x40 },
		{ 0x2D, 0xFE }, { 0x3D, 0 }, { 0x4D, 0xFF }, { 0x5D, 2 }, { 0x6D, 0x80 }, { 0x7D, 15 },
		{ 0x0F, 0x20 }, { 0x1F, 0x18 }, { 0x2F, 0x10 }, { 0x3F, 0x0C }, { 0x4F, 8 }, { 0x5F, 0xFC }, { 0x6F, 4 }, { 0x7F, 0xFE } };
	for (unsigned i = 0; i < sizeof set / 2; i++) schip_write(c, set[i][0], set[i][1]);
	for (int v = 0; v < 8; v++) {
		const uint8_t voice[8] = { 0x30, (uint8_t)(0x28 + v), 0xFF, 0x3F, (uint8_t)v, 0xFF, 0xE4, 0 };
		for (int k = 0; k < 8; k++) schip_write(c, (uint8_t)(16 * v + k), voice[k]);
	}
	schip_write(c, 0x4C, 0xFF);
}

uint32_t bench_run(struct schip *c, uint32_t sum, int n)
{
	int16_t out[64];
	for (; n > 0; n -= 32) {
		schip_run(c, out, 32);
		for (int i = 0; i < 64; i++) sum = (sum ^ (uint16_t)out[i]) * 16777619u;
	}
	return sum;
}
