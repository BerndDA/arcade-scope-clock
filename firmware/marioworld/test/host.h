/* Our console on the Mac with Super Mario World in it, and the ways through the game as simulator/tools/mario-world has
 * them (smwway.h there): N:BUTTONS, N=ADDRESS,BYTE, N@LEVEL, N+DX; those of scenes.js count from the map (host_map) */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "ipl.h"
#include "way.h"

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4];
static struct console c;
static int host_carry;
static uint16_t host_pad;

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
	host_carry = host_pad = 0;
}
static inline void host_word(const char *w, int n)
{
	char *q;
	unsigned to, val;
	if (strtol(w, &q, 10) != n) return;
	if (*q == '=' && sscanf(q + 1, "%x,%x", &to, &val) == 2 && to < 0x20000) ram[to] = (uint8_t)val;
	if (*q == '+') host_carry = atoi(q + 1);
	if (*q == '@') way_place(ram, (int)strtol(q + 1, NULL, 16));
	if (*q != ':') return;
	host_pad = 0;
	for (int b = 0; b < 12; b++) if (strchr(q + 1, "BYsSudlrAXLR"[b])) host_pad |= (uint16_t)(0x8000 >> b);
}
static inline void host_frame(int n, char **way, int ways)
{
	for (int i = 0; i < ways; i++) host_word(way[i], n);
	if (host_carry) way_carry(ram, host_carry);
	con_frame(&c, host_pad);
}
static inline void host_map(void)   /* from power on to the map of a new game */
{
	for (int n = 1; n <= WAY_MAP; n++) con_frame(&c, way_start(n));
}
