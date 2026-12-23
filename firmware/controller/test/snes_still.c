/* SNES TUNES' picture of a real song: `snes_still FILE.spc SECONDS OUT.svg [SECONDS OUT.svg ...]`, the times rising;
 * and how many orbits its pictures take up to there (625: 50 a second) */
#include <stdlib.h>

#include "stune.h"
#include "svg.h"
#include "svoices.h"

static uint8_t file[0x20000], ram[0x10004];
static struct stune tune;
static struct svoices voices;
static struct scope_dl dl;
static void told(uint32_t t, uint8_t adr, uint8_t val) { (void)t; if (adr == 0x4C) svoices_strike(&voices, val); }

int main(int argc, char **argv)
{
	FILE *f = argc > 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);
	if (!stune_load(&tune, file, size, ram)) return 2;
	svoices_start(&voices);
	tune.out = told;
	stune_registers(&tune);
	int most = 0;
	long sum = 0, n = 0;
	for (uint32_t t = 0, i = 2; i + 1 < (uint32_t)argc;) {
		stune_run(&tune, t += 640);
		svoices_look(&voices, &tune.chip, t);
		struct scope_snes s = {.title = tune.title, .game = tune.game, .loaded = -1.0f, .index = 1, .count = 18, .now = (float)t / 32000.0f, .seconds = (int)(t / 32000), .length = (int)tune.seconds + 8};
		for (int k = 0; k < 8; k++) s.voice[k] = (struct scope_snes_voice){voices.v[k].note, voices.v[k].level, voices.v[k].pan, voices.v[k].struck};
		scope_dl_begin(&dl, 0, 0);
		scope_scene_snes(&dl, &s);
		const int o = scope_dl_orbits(&dl);
		most = o > most ? o : most;
		sum += o;
		n++;
		if (s.now >= (float)atof(argv[i])) { if (!svg_list(argv[i + 1], &dl, 800)) return 1; i += 2; }
	}
	printf("%s: %ld orbits a picture, at most %d\n", tune.title, sum / n, most);
	return 0;
}
