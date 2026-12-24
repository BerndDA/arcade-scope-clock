/*
 * F-Zero without a window: fz_host ROM FRAMES [keys ...] [--shot=N,N,...] [--dir=DIR]
 * keys: FRAME:BUTTONS (held from that frame on; "-" none), of B Y s(elect) S(tart) u d l r A X L R.
 *       FRAME=ADDRESS,BYTE (hex) writes a byte to the RAM, $7E0000 on.
 * --shot: those frames as DIR/N.ppm, beside them the RAM, the video RAM, the colours, the picture chip's settings with the sprites, and the lines' matrix.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fz.h"
#include "snes.h"

static uint8_t rom[1 << 20], pix[512 * 480 * 4];

static void dump(const char *dir, int f, const char *ext, const void *p, size_t n)
{
	char name[512];
	snprintf(name, sizeof name, "%s/%d.%s", dir, f, ext);
	FILE *o = fopen(name, "wb");
	if (!o || fwrite(p, 1, n, o) != n) { perror(name); exit(1); }
	fclose(o);
}

int main(int argc, char **argv)
{
	const char *dir = ".", *shots = "", *KEYS = "BYsSudlrAXLR";
	FILE *f = fopen(argc > 2 ? argv[1] : "", "rb");
	if (!f) { fprintf(stderr, "fz_host ROM FRAMES ...\n"); return 1; }
	const int len = (int)fread(rom, 1, sizeof rom, f), frames = atoi(argv[2]);
	fclose(f);
	Snes *snes = snes_init();
	if (!snes_loadRom(snes, rom, len)) return 1;
	for (int i = 3; i < argc; i++) {
		if (!strncmp(argv[i], "--shot=", 7)) shots = argv[i] + 7;
		else if (!strncmp(argv[i], "--dir=", 6)) dir = argv[i] + 6;
	}
	for (int n = 1; n <= frames; n++) {
		for (int i = 3; i < argc; i++) {
			const char *w = strpbrk(argv[i], ":=");
			unsigned to, val;
			if (argv[i][0] == '-' || !w || atoi(argv[i]) != n) continue;
			if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < sizeof snes->ram) snes->ram[to] = (uint8_t)val; }
			else for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, strchr(w + 1, KEYS[b]) != NULL);
		}
		snes_runFrame(snes);
		static int16_t snd[2 * 534];
		snes_setSamples(snes, snd, 534);
		bool shot = false;
		for (const char *s = shots; *s; s += strcspn(s, ",") + (s[strcspn(s, ",")] == ',')) shot |= atoi(s) == n;
		if (!shot) continue;
		snes_setPixels(snes, pix);
		static uint8_t rgb[256 * 240 * 3];
		for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) for (int k = 0; k < 3; k++)
			rgb[3 * (256 * y + x) + k] = pix[4 * (512 * 2 * y + 2 * x) + 2 - k];   /* (bgrx) */
		char name[512];
		snprintf(name, sizeof name, "%s/%d.ppm", dir, n);
		FILE *o = fopen(name, "wb");
		if (!o) { perror(name); return 1; }
		fprintf(o, "P6 256 240 255\n");
		fwrite(rgb, 1, sizeof rgb, o);
		fclose(o);
		dump(dir, n, "ram", snes->ram, sizeof snes->ram);
		dump(dir, n, "vram", snes->ppu->vram, sizeof snes->ppu->vram);
		dump(dir, n, "cgram", snes->ppu->cgram, sizeof snes->ppu->cgram);
		static struct fz_ppu p;
		fz_ppu(&p, snes->ppu);
		dump(dir, n, "ppu", &p, sizeof p);
		dump(dir, n, "lines", fz_lines, sizeof fz_lines);
	}
	return 0;
}
