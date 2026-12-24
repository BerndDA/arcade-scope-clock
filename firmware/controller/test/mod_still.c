/* MOD TUNES' picture of a real song: `mod_still FILE.mod SECONDS OUT.svg`; and how many orbits its pictures take up to there */
#include <stdlib.h>

#include "mod.h"
#include "svg.h"

static uint8_t file[0x100000];
static struct mod mod;
static struct scope_dl dl;

int main(int argc, char **argv)
{
	FILE *f = argc == 4 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);
	if (!mod_load(&mod, file, size, 44100)) { printf("not a song for us\n"); return 1; }
	const uint32_t length = mod_length(&mod);
	int most = 0;
	long sum = 0, n = 0;
	while (mod.played < (uint32_t)atoi(argv[2]) * 44100u) {
		float x[882];
		mod_run(&mod, x, 882);
		struct scope_mod s = {.channels = mod.channels, .row = mod.row, .title = mod.title, .index = 1, .count = 12, .seconds = (int)(mod.played / 44100), .length = (int)(length / 44100) + 6};
		for (int c = 0; c < mod.channels; c++) {
			mod_look(&mod, c, s.wave[c], SCOPE_MOD_WAVE, 350.0f);
			for (int r = 0; r < SCOPE_MOD_ROWS; r++) {
				const int row = mod.row + r - SCOPE_MOD_ROWS / 2;
				s.cell[r][c].note = -1;
				if (row < 0 || row > 63) continue;
				const struct mod_cell m = mod_cell(&mod, row, c);
				s.cell[r][c] = (struct scope_mod_cell){m.note, m.sample};
			}
		}
		scope_dl_begin(&dl, 0, 0);
		scope_scene_mod(&dl, &s);
		const int o = scope_dl_orbits(&dl);
		most = o > most ? o : most;
		sum += o;
		n++;
	}
	if (!svg_list(argv[3], &dl, 800)) return 1;
	printf("%s: %lu s; %ld orbits a picture, at most %d\n", mod.title, (unsigned long)(length / 44100), n ? sum / n : 0, most);
	return 0;
}
