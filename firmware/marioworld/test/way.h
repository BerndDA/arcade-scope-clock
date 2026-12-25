/* The ways through the game without a player, the same on the Pico and the Mac: from power on to the map of a new game,
 * from there into a level; there flown through (the hero carried on, unhurt), or running and jumping by keys */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define WAY_MAP 1944
#define WAY_LEVEL (WAY_MAP + 230)   /* one plays by now */

/* The hero to a level's place on the maps ($7ED000 has each place's number, the main map's first) */
static inline bool way_place(uint8_t *ram, int level)
{
	for (int i = 0; i < 0x800; i++) if (ram[0xD000 + i] == level) {
		const int x = (i & 15) | (i >> 4 & 16), y = (i >> 4 & 15) | (i >> 5 & 16);
		const struct { int at, is; } put[] = {{0x1F17, 16 * x + 8}, {0x1F19, 16 * y + 8}, {0x1F1F, x}, {0x1F21, y}};
		ram[0x1F11] = i >= 0x400;
		for (int k = 0; k < 4; k++) { ram[put[k].at] = (uint8_t)put[k].is; ram[put[k].at + 1] = (uint8_t)(put[k].is >> 8); }
		return true;
	}
	return false;
}
static inline void way_carry(uint8_t *ram, int dx)
{
	if (ram[0x100] != 0x14) return;
	const int x = (ram[0x94] | ram[0x95] << 8) + dx;
	ram[0x94] = (uint8_t)x; ram[0x95] = (uint8_t)(x >> 8);
	ram[0x7D] = ram[0x7B] = 0;
	ram[0x1497] = 0x7F;
}
static inline uint16_t way_start(int n)   /* START, then B through the menus and the first message */
{
	static const uint16_t from[] = {700, 800, 1200, 1700};
	uint16_t k = n >= 600 && n < 610 ? 0x1000 : 0;
	for (int i = 0; i < 4; i++) if (n >= from[i] && n < from[i] + 10) k = 0x8000;
	return k;
}
/* Before frame n: what is put into the RAM; the buttons */
static inline uint16_t way_keys(uint8_t *ram, int n, int level, bool fly)
{
	if (n <= WAY_MAP) return way_start(n);
	n -= WAY_MAP;
	if (n == 1) way_place(ram, level);
	if (n >= 6 && n < 16) return 0x8000;
	if (n < 230) return 0;
	if (fly) { if (n == 230) ram[0x19] = 2; way_carry(ram, 3); return 0; }
	return (uint16_t)(0x4100 | (n % 90 < 28 ? 0x8000 : 0));   /* right, fast, and a jump now and then */
}
#define WAY_RUN 3400      /* the tests' run: this level, so many frames */
#define WAY_RUN_LEVEL 0x15
