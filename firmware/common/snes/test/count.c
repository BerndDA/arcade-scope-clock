/* Which instructions the game uses, for hot65.txt and hotspc.txt: `count rom.sfc ipl.bin FRAMES [KEYS ...]` (keys as
 * simulator/tools/mario-kart/scenes.js has them; without: game.h's run): a line for each, its name and how often */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "console.h"

uint32_t w65_count[1024], spc_count[256];
static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb");
	if (!f || !g || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	uint16_t pad = 0;
	for (int n = 1; n <= atoi(argv[3]); n++) {
		if (argc == 4) pad = keys(n);
		for (int i = 4; i < argc; i++) {
			unsigned to, val;
			const char *w = strpbrk(argv[i], ":=");
			if (!w || atoi(argv[i]) != n) continue;
			if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < 0x20000) ram[to] = (uint8_t)val; continue; }
			pad = 0;
			for (int b = 0; b < 12; b++) if (strchr(w + 1, "BYsSudlrAXLR"[b])) pad |= (uint16_t)(0x8000 >> b);
		}
		con_frame(&c, pad);
	}
	static const char *const M[] = { "ww", "wb", "bw", "bb" };
	for (int i = 0; i < 1024; i++) if (w65_count[i]) printf("%s_%02x %u\n", M[i >> 8], i & 255, w65_count[i]);
	for (int i = 0; i < 256; i++) if (spc_count[i]) printf("%02x %u\n", i, spc_count[i]);
	return 0;
}
