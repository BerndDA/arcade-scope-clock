/* The game's twenty tracks as lines, for the flash: each race started in our console with that track's number put into
 * the game's memory, then traced as on the Mac (smk_trace): `tracks rom.sfc ipl.bin out.bin` */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "game.h"
#include "smklines.h"
#include "tracks.h"

#define KINDS 0x1EC2F   /* the game's own table: which tiles a track has */

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb"), *o = fopen(argv[3], "wb");
	if (!f || !g || !o || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	int bad = 0;
	for (int k = 0; k < KART_TRACKS; k++) {
		static struct smk_track t;
		int since = 0;
		c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
		con_reset(&c, ipl);
		for (int i = 1; i < 2500 && since < 200; i++) {
			con_frame(&c, i < 1560 ? keys(i) : 0);
			if (i >= 1240 && ram[0x36] != 2) { ram[0x124] = (uint8_t)k; ram[0x126] = rom[KINDS + k]; }
			if (ram[0x36] == 2) since++;
		}
		memset(&t, 0, sizeof t);
		uint32_t h = 2166136261u;
		for (int i = 0; i < 0x4000; i++) h = (h ^ ram[0x10000 + i]) * 16777619u;
		uint16_t color[256];
		memcpy(color, c.cg, 512);
		const bool ok = since >= 200 && ram[0x124] == k && smk_trace(&t, ram + 0x10000, ram + 0xB00, (const uint16_t *)(void *)vram, color);
		smk_map_by_hand(&t, k);
		int n[8] = {0};
		for (int i = 0; i < t.n; i++) n[t.line[i].kind]++;
		printf("track %2d: kind %d, map %08x, %3d lines, %4d points (road %d panel %d coin %d wall %d mark %d paint %d start %d)%s\n", k, ram[0x126] >> 1, h, t.n, t.verts,
		       n[SMK_ROAD], n[SMK_PANEL], n[SMK_COIN], n[SMK_WALL], n[SMK_MARK], n[SMK_PAINT], n[SMK_START], ok ? "" : "  FAILED");
		bad += !ok;
		fwrite(&t, 1, sizeof t, o);
		if (argc > 4) { char s[300]; snprintf(s, sizeof s, "%s/%d.ram", argv[4], k); FILE *q = fopen(s, "wb"); fwrite(ram, 1, 0x20000, q); fclose(q); }
	}
	return fclose(o) || bad;
}
