/* LakeSnes over the same run: the sound side's boot ROM, its memory and video memory after each frame, to a file: `whole_lake rom.sfc FRAMES out` */
#include <stdio.h>
#include <stdlib.h>

#include "snes.h"
#include "smk.h"
#include "game.h"
static uint8_t image[1 << 20];
int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *o = fopen(argv[3], "wb");
	const int len = (int)fread(image, 1, sizeof image, f), n = atoi(argv[2]);
	Snes *g = snes_init();
	smk_dsp_reset();
	snes_loadRom(g, image, len);
	for (int i = 0; i < 64; i++) fputc(apu_read(g->apu, (uint16_t)(0xFFC0 + i)), o);
	for (int i = 1; i <= n; i++) {
		const uint16_t k = keys(i);
		snes_setButtonState(g, 1, 0, k >> 15 & 1);
		snes_setButtonState(g, 1, 4, k >> 11 & 1);
		snes_setButtonState(g, 1, 6, k >> 9 & 1);
		snes_runFrame(g);
		static int16_t s[1068];
		snes_setSamples(g, s, 534);
		fwrite(g->ram, 1, 0x20000, o);
		fwrite(g->ppu->vram, 1, 0x10000, o);
	}
	return fclose(o);
}
