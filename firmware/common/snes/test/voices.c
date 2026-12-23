/* svoices.c: `voices file.spc ...`: is what it measures music? All notes of a song should lie on one scale of semitones
 * (wherever that begins), however different its samples are. For each song: how many notes have a pitch, how far they
 * are from the scale (0.25 would be chance), and how many are inverted on one side, which a mix to mono takes away */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../stune.h"
#include "../svoices.h"

static uint8_t file[0x20000], ram[0x10004];
static struct stune tune;
static struct svoices s;
static void told(uint32_t t, uint8_t adr, uint8_t val) { (void)t; if (adr == 0x4C) svoices_strike(&s, val); }

int main(int argc, char **argv)
{
	int fail = 0;
	for (int i = 1; i < argc; i++) {
		FILE *f = fopen(argv[i], "rb");
		if (!f) return 2;
		const size_t size = fread(file, 1, sizeof file, f);
		fclose(f);
		if (!stune_load(&tune, file, size, ram)) return 2;
		svoices_start(&s);
		tune.out = told;
		stune_registers(&tune);
		static float notes[20000];
		int n = 0, all = 0, inverted = 0, waits[8] = {0};
		for (uint32_t t = 0; t < 60 * 32000; ) {
			stune_run(&tune, t += 534);
			svoices_look(&s, &tune.chip, t);
			for (int v = 0; v < 8; v++) {
				if (s.v[v].struck) waits[v] = 3;
				if (!waits[v] || --waits[v] || s.v[v].level < 0.02f) continue;    /* (when its pitch has settled) */
				all++;
				inverted += (int8_t)tune.chip.reg[16 * v] * (int8_t)tune.chip.reg[16 * v + 1] < 0;
				if (s.v[v].note >= 0.0f && n < 20000) notes[n++] = s.v[v].note;
			}
		}
		float x = 0, y = 0, off = 0, lo = 200, hi = 0;
		for (int k = 0; k < n; k++) { x += cosf(6.2831853f * notes[k]); y += sinf(6.2831853f * notes[k]); lo = fminf(lo, notes[k]); hi = fmaxf(hi, notes[k]); }
		const float base = atan2f(y, x) / 6.2831853f;
		for (int k = 0; k < n; k++) { const float d = notes[k] - base; off += fabsf(d - roundf(d)); }
		off = n ? off / (float)n : 0;
		/* our own song (song.py): 500 to 1250 Hz. The others: to be read (drums and slides are off the scale rightly) */
		const bool bad = !strcmp(tune.title, "asks ENDX") && (fabsf(lo - 71.21f) > 0.05f || fabsf(hi - 87.08f) > 0.05f || n < 700);
		printf("voices: %-24s %4d notes, %3d %% with a pitch, %.2f semitones off the scale, from %.0f to %.0f; %d %% inverted; %d samples%s\n", tune.title, all, all ? 100 * n / all : 0, (double)off, (double)lo, (double)hi, all ? 100 * inverted / all : 0, s.samples, bad ? "  BAD" : "");
		fail |= bad;
	}
	return fail;
}
