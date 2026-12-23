/* The Pico's sound on the Mac: `sound rom ipl FRAMES FROM OUT KEYS ...`: the SID's writes to OUT.sid, as simulator/tools/mario-kart's sound_host.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sound.h"

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;
static FILE *o;
static uint32_t writes, before;
static void out(uint32_t us, uint8_t reg, uint8_t val)
{
	if (us < before) { fprintf(stderr, "back in time\n"); exit(1); }
	before = us;
	fprintf(o, "%u %d %d\n", us, reg, val);
	writes++;
}
int main(int argc, char **argv)
{
	if (argc < 6) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb");
	char name[1024];
	snprintf(name, sizeof name, "%s.sid", argv[5]);
	o = fopen(name, "w");
	if (!f || !g || !o || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	const int frames = atoi(argv[3]), from = atoi(argv[4]);
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	sound_start(&c, out);
	uint16_t pad = 0;
	for (int n = 1; n <= frames; n++) {
		for (int i = 6; i < argc; i++) {
			const char *w = strchr(argv[i], ':');
			if (!w || atoi(argv[i]) != n) continue;
			pad = 0;
			for (int b = 0; b < 12; b++) if (strchr(w + 1, "BYsSudlrAXLR"[b])) pad |= (uint16_t)(0x8000 >> b);
		}
		sound_frame(&c, n < from ? 0 : (uint32_t)(n - from) * 16639u, n >= from);
		con_frame(&c, pad);
		sound_end(&c);
	}
	fprintf(stderr, "%u writes a second\n", (unsigned)((float)writes * 60.1f / (float)(frames - from + 1)));
	return fclose(o);
}
