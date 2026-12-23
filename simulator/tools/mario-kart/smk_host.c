/*
 * Super Mario Kart without a window: smk_host ROM FRAMES [keys ...] [--shot=N,N,...] [--dir=DIR] [--log]
 * keys: FRAME:BUTTONS (held from that frame on; "-" none), of B Y s(elect) S(tart) u d l r A X L R.
 *       FRAME@X,Y,HEADING puts the player's kart there (map pixels; 65536 a turn, clockwise from north).
 *       FRAME=ADDRESS,BYTE (hex) writes a byte to the RAM, $7E0000 on.
 * --shot: those frames as DIR/N.ppm, the RAM and the video RAM beside them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smk.h"
#include "smkppu.h"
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
	bool log = false;
	FILE *f = fopen(argc > 2 ? argv[1] : "", "rb");
	if (!f) { fprintf(stderr, "smk_host ROM FRAMES ...\n"); return 1; }
	int len = (int)fread(rom, 1, sizeof rom, f), frames = atoi(argv[2]);
	fclose(f);
	Snes *snes = snes_init();
	smk_dsp_reset();
	if (!snes_loadRom(snes, rom, len)) return 1;
	for (int i = 3; i < argc; i++) {
		if (!strncmp(argv[i], "--shot=", 7)) shots = argv[i] + 7;
		else if (!strncmp(argv[i], "--dir=", 6)) dir = argv[i] + 6;
		else if (!strcmp(argv[i], "--log")) log = true;
	}
	static struct smk_dsp was;
	for (int n = 1; n <= frames; n++) {
		for (int i = 3; i < argc; i++) {
			const char *c = strchr(argv[i], ':'), *at = strchr(argv[i], '@');
			int p[3];
			if (argv[i][0] != '-' && at && atoi(argv[i]) == n && sscanf(at + 1, "%d,%d,%d", &p[0], &p[1], &p[2]) == 3) {
				static const struct { uint8_t at, from; } put[] = {{0x18, 0}, {0x1C, 1}, {0x2A, 2}, {0x9C, 2}, {0xA4, 2}, {0x22, 3}, {0x24, 3}};
				for (unsigned k = 0; k < sizeof put / sizeof put[0]; k++) {
					const int v = put[k].from < 3 ? p[put[k].from] : 0;
					snes->ram[0x1000 + put[k].at] = (uint8_t)v;
					snes->ram[0x1001 + put[k].at] = (uint8_t)(v >> 8);
				}
			}
			const char *w = strchr(argv[i], '=');
			unsigned to, val;
			if (argv[i][0] != '-' && w && atoi(argv[i]) == n && sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < sizeof snes->ram) snes->ram[to] = (uint8_t)val;
			if (argv[i][0] == '-' || !c || atoi(argv[i]) != n) continue;
			for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, strchr(c + 1, KEYS[b]) != NULL);
		}
		snes_runFrame(snes);
		static int16_t snd[2 * 534];
		snes_setSamples(snes, snd, 534);
		static uint8_t screen;
		static int since;
		if (snes->ram[0x36] != screen) { screen = snes->ram[0x36]; since = n; }
		const struct smk_dsp *d = smk_dsp();
		bool shot = false;
		for (const char *s = shots; *s; s += strcspn(s, ",") + (s[strcspn(s, ",")] == ',')) shot |= atoi(s) == n;
		if (log && (shot || n % 60 == 0)) {
			printf("%d: mode %d%s, bright %d; screen %02x for %d; dsp", n, snes->ppu->mode, snes->ppu->forcedBlank ? " blank" : "", snes->ppu->brightness, snes->ram[0x36], n - since);
			for (int k = 0; k < 64; k++) if (d->count[k] != was.count[k]) printf(" %02x:%u", k, d->count[k] - was.count[k]);
			for (uint32_t k = was.cameras; k < d->cameras; k++) {
				const struct smk_camera *c = &d->camera[k % SMK_CAMERAS];
				printf("; camera");
				for (int j = 0; j < 7; j++) printf(" %d", c->in[j]);
				printf(" ->");
				for (int j = 0; j < 4; j++) printf(" %d", c->out[j]);
			}
			printf("\n");
			if (shot) for (uint32_t k = was.points; k < d->points; k++) {
				const struct smk_point *p = &d->point[k % SMK_POINTS];
				printf("   point (camera %u) %d %d %d -> %d %d %d\n", p->camera, p->in[0], p->in[1], p->in[2], p->out[0], p->out[1], p->out[2]);
			}
		}
		was = *d;
		if (!shot) continue;
		snes_setPixels(snes, pix);
		static uint8_t rgb[256 * 240 * 3];
		for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) for (int k = 0; k < 3; k++)
			rgb[3 * (256 * y + x) + k] = pix[4 * (512 * 2 * y + 2 * x) + 3 - 1 - k];   /* (bgrx) */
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
		static struct smk_ppu ppu;
		smk_ppu(&ppu, snes->ppu);
		dump(dir, n, "ppu", &ppu, sizeof ppu);
	}
	return 0;
}
