/* Our whole console beside LakeSnes with the same keys: `whole rom.sfc theirs FRAMES`: the memory after
 * each frame; theirs: whole_lake's file, first the sound side's boot ROM */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../console.h"
#include "game.h"

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb");
	if (!f || fread(rom, 1, 0x80000, f) != 0x80000) return 2;
	fclose(f);
	FILE *t = fopen(argv[2], "rb");
	if (!t || fread(ipl, 1, 64, t) != 64) return 2;
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	static uint8_t their[0x20000 + 0x10000];
	int same = 0, close = 0;
	uint32_t idle = 0;
	const int n = atoi(argv[3]);
	for (int i = 1; i <= n; i++) {
		con_frame(&c, keys(i));
		if (fread(their, 1, sizeof their, t) != sizeof their) continue;
		int d = 0, v = 0;
		for (int k = 0; k < 0x20000; k++) d += ram[k] != their[k];
		for (int k = 0; k < 0x10000; k++) v += vram[k] != their[0x20000 + k];
		same += !d && !v; close += d < 64;
		if (i % 100 == 0) {
			printf("frame %4d: %5d bytes of the memory and %5d of the video memory apart; waited %4.1f%% of the time", i, d, v, (c.cpu.idle - idle) / 100.0 / 357368 * 100);
			idle = c.cpu.idle;
			int m = 0;
			for (int k = 0; k < 0x20000 && m < 6; k++) if (ram[k] != their[k]) { printf(" %05x:%02x/%02x", k, ram[k], their[k]); m++; }
			puts("");
		}
	}
	printf("%d of %d frames the same to the byte, %d within 64 bytes\n", same, n, close);
	return 0;
}
