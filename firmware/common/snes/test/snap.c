/* Songs for the test, from the owner's own game: `snap rom.sfc OUT_DIR TRACK` (0 to 19; 0 also the title and the menu): Super Mario Kart in LakeSnes with the tests' keys
 * (game.h), its sound side as .spc files: the title, the menus, and the first seconds of the tracks' races */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snes.h"
#include "smk.h"
#include "game.h"

static void save(const char *dir, const char *name, const Snes *g)
{
	static uint8_t f[0x10200];
	const Apu *const a = g->apu;
	const Spc *const s = a->spc;
	char path[1024];

	memset(f, 0, sizeof f);
	memcpy(f, "SNES-SPC700 Sound File Data v0.30\x1A\x1A\x1A\x1E", 37);
	f[0x25] = (uint8_t)s->pc; f[0x26] = (uint8_t)(s->pc >> 8);
	f[0x27] = s->a; f[0x28] = s->x; f[0x29] = s->y; f[0x2B] = s->sp;
	f[0x2A] = (uint8_t)(s->n << 7 | s->v << 6 | s->p << 5 | s->b << 4 | s->h << 3 | s->i << 2 | s->z << 1 | s->c);
	snprintf((char *)f + 0x2E, 32, "%s", name);
	snprintf((char *)f + 0x4E, 32, "Super Mario Kart");
	memcpy(f + 0xA9, "06010000", 8);
	memcpy(f + 0x100, a->ram, 0x10000);
	for (int i = 0; i < 4; i++) f[0x1F4 + i] = a->inPorts[i];
	for (int i = 0; i < 3; i++) f[0x1FD + i] = a->timer[i].counter;
	f[0x1F2] = a->dspAdr;
	memcpy(f + 0x10100, a->dsp->ram, 128);
	memcpy(f + 0x101C0, a->ram + 0xFFC0, 64);
	snprintf(path, sizeof path, "%s/%s.spc", dir, name);
	FILE *o = fopen(path, "wb");
	if (!o || fwrite(f, 1, sizeof f, o) != sizeof f || fclose(o)) { fprintf(stderr, "can't write %s\n", path); exit(1); }
}

int main(int argc, char **argv)
{
	static uint8_t image[1 << 20];
	FILE *f = argc > 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const int len = (int)fread(image, 1, sizeof image, f), head = len & 0x3FF;
	const int track = atoi(argv[3]);
	char name[32];
	Snes *g = snes_init();
	smk_dsp_reset();
	snes_loadRom(g, image, len);
	for (int i = 1; i <= 2400; i++) {
		const uint16_t k = keys(i);
		for (int b = 0; b < 12; b++) snes_setButtonState(g, 1, b, k >> (15 - b) & 1);
		snes_runFrame(g);
		if (!track && i == 330) save(argv[2], "title", g);
		if (!track && i == 900) save(argv[2], "menu", g);
		if (i >= 1240 && g->ram[0x36] != 2) { g->ram[0x124] = (uint8_t)track; g->ram[0x126] = image[head + 0x1EC2F + track]; }
	}
	snprintf(name, sizeof name, "race-%c", 'A' + track);
	save(argv[2], name, g);
	return 0;
}
