/* The sound as a file: sound_host ROM FRAMES FROM OUT keys...: OUT.sid, the SID's writes ("us reg value"), and OUT.raw,
 * the SNES' own sound, 48 kHz mono; keys as smk_host's FRAME:BUTTONS. For firmware/common/gameboy/test/sound.js */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smk.h"
#include "smksid.h"
#include "snes.h"

static uint8_t rom[1 << 20];
static FILE *sid;
static double base;
static int writes;
static void emit(void *ctx, uint32_t us, uint8_t reg, uint8_t val)
{
	(void)ctx;
	fprintf(sid, "%.0f %d %d\n", base + us, reg, val);
	writes++;
}

int main(int argc, char **argv)
{
	const char *keys = "BYsSudlrAXLR";
	char name[1024];
	FILE *f = argc > 4 ? fopen(argv[1], "rb") : NULL, *raw;
	if (!f) { fprintf(stderr, "sound_host ROM FRAMES FROM OUT keys...\n"); return 1; }
	const int len = (int)fread(rom, 1, sizeof rom, f), frames = atoi(argv[2]), from = atoi(argv[3]);
	fclose(f);
	snprintf(name, sizeof name, "%s.sid", argv[4]);
	sid = fopen(name, "w");
	snprintf(name, sizeof name, "%s.raw", argv[4]);
	raw = fopen(name, "wb");
	Snes *s = snes_init();
	smk_dsp_reset();
	if (!sid || !raw || !snes_loadRom(s, rom, len)) return 1;
	smk_sid_reset();
	double due = 0.0;
	uint32_t start = 0;
	for (int n = 1; n <= frames; n++) {
		for (int i = 5; i < argc; i++) {
			const char *c = strchr(argv[i], ':');
			if (c && atoi(argv[i]) == n) for (int b = 0; b < 12; b++) snes_setButtonState(s, 1, b, strchr(c + 1, keys[b]) != NULL);
		}
		snes_runFrame(s);
		struct smk_sound t[64];
		uint32_t now;
		const int nt = smk_sound_take(t, 64, &now);
		static int16_t pcm[2 * 900];
		due += 48000.0 / 60.0988;
		const int m = (int)due;
		due -= m;
		snes_setSamples(s, pcm, m);
		if (n < from) { start = now; continue; }
		for (int i = 0; i < nt; i++) {
			base = (double)(t[i].at - start) * 1e6 / 32040.0;
			smk_sid_tick(&t[i], emit, NULL);
		}
		for (int i = 0; i < m; i++) { const int16_t v = (int16_t)((pcm[2 * i] + pcm[2 * i + 1]) / 2); fwrite(&v, 2, 1, raw); }
	}
	fprintf(stderr, "%.0f writes a second\n", writes * 60.0988 / (frames - from + 1));
	return fclose(sid) || fclose(raw);
}
