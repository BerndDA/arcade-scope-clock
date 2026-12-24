/* Our console on the Mac with F-Zero in it, and the ways through the game as simulator/tools/f-zero/scenes.js has them:
 * FRAME:BUTTONS, held from that frame on, FRAME=ADDRESS,BYTE a byte into the RAM */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "ipl.h"

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4];
static struct console c;

static inline void host_load(const char *name, void *p, size_t n)
{
	FILE *f = fopen(name, "rb");
	if (!f || fread(p, 1, n, f) != n) { perror(name); exit(2); }
	fclose(f);
}
static inline void host_on(void)
{
	memset(ram, 0, sizeof ram); memset(vram, 0, sizeof vram); memset(aram, 0, sizeof aram);
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, con_own_ipl);
}
/* The buttons in frame n, and what is put into the RAM before it */
static inline uint16_t host_keys(int n, char **way, int ways)
{
	static uint16_t pad;
	if (n <= 1) pad = 0;
	for (int i = 0; i < ways; i++) {
		const char *w = strpbrk(way[i], ":=");
		unsigned to, val;
		if (!w || atoi(way[i]) != n) continue;
		if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < 0x20000) ram[to] = (uint8_t)val; continue; }
		pad = 0;
		for (int b = 0; b < 12; b++) if (strchr(w + 1, "BYsSudlrAXLR"[b])) pad |= (uint16_t)(0x8000 >> b);
	}
	return pad;
}
