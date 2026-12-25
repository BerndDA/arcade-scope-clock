/* Keys and more for a frame, in words, for smw_host.c and smw_play.c: N:BUTTONS held from frame N on, "-" none (B Y
 * s(elect) S(tart) u d l r A X L R); N=ADDRESS,BYTE writes to the RAM; N@LEVEL (hex, $01 to $5C) puts the hero on
 * that level's place on the maps; N+DX: from then on he is carried DX pixels a frame, unhurt */
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snes.h"

static int way_carry;
static void way_word(Snes *snes, const char *k, int n)
{
	static const char KEYS[] = "BYsSudlrAXLR";
	char *w;
	unsigned to, val;
	if (strtol(k, &w, 10) != n) return;
	if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < sizeof snes->ram) snes->ram[to] = (uint8_t)val; }
	else if (*w == '+') way_carry = atoi(w + 1);
	else if (*w == ':') for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, memchr(w + 1, KEYS[b], strcspn(w + 1, " ")) != NULL);
	else if (*w == '@') {
		const uint8_t level = (uint8_t)strtol(w + 1, NULL, 16);
		for (int i = 0; i < 0x800; i++) if (snes->ram[0xD000 + i] == level) {   /* $7ED000: each place's level, the main map's first */
			snes->ram[0x1F11] = i >= 0x400;
			const int x = (i & 15) | (i >> 4 & 16), y = (i >> 4 & 15) | (i >> 5 & 16);
			const struct { int at, is; } put[] = {{0x1F17, 16 * x + 8}, {0x1F19, 16 * y + 8}, {0x1F1F, x}, {0x1F21, y}};
			for (int k = 0; k < 4; k++) { snes->ram[put[k].at] = (uint8_t)put[k].is; snes->ram[put[k].at + 1] = (uint8_t)(put[k].is >> 8); }
			return;
		}
		fprintf(stderr, "no level %02x on the maps\n", level);
	}
}
static void way_frame(Snes *snes)   /* before each frame */
{
	if (!way_carry || snes->ram[0x100] != 0x14) return;
	const int x = (snes->ram[0x94] | snes->ram[0x95] << 8) + way_carry;
	snes->ram[0x94] = (uint8_t)x; snes->ram[0x95] = (uint8_t)(x >> 8);
	snes->ram[0x7D] = snes->ram[0x7B] = 0;
	snes->ram[0x1497] = 0x7F;
}
