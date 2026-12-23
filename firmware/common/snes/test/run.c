/* The run alone, on the Mac: `run rom.sfc ipl.bin FRAMES`: the memory's checksum every 100 frames */
#include <stdio.h>
#include <stdlib.h>

#include "game.h"
#include "sum.h"

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb");
	if (!f || !g || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	for (int i = 1; i <= atoi(argv[3]); i++) {
		con_frame(&c, keys(i));
		if (i % 100 == 0) printf("%d %08x\n", i, sum(&c));
	}
	return 0;
}
