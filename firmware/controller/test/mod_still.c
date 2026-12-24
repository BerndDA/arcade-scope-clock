/* MOD TUNES' picture of a real song: `mod_still FILE.mod|FILE.xmc SECONDS OUT.svg`; and how many orbits its pictures take up to there */
#include <stdlib.h>

#include "song.h"
#include "svg.h"

static uint8_t file[0x100000];
static struct song song;
static struct scope_dl dl;

int main(int argc, char **argv)
{
	FILE *f = argc == 4 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);
	if (!song_load(&song, file, size, 44100)) { printf("not a song for us\n"); return 1; }
	const uint32_t length = song_length(&song);
	int most = 0;
	long sum = 0, n = 0;
	while (song_played(&song) < (uint32_t)atoi(argv[2]) * 44100u) {
		float x[882];
		song_run(&song, x, 882);
		struct scope_mod s = {.title = song_title(&song), .index = 1, .count = 12, .seconds = (int)(song_played(&song) / 44100), .length = (int)(length / 44100) + 6};
		song_picture(&song, &s);
		scope_dl_begin(&dl, 0, 0);
		scope_scene_mod(&dl, &s);
		const int o = scope_dl_orbits(&dl);
		most = o > most ? o : most;
		sum += o;
		n++;
	}
	if (!svg_list(argv[3], &dl, 800)) return 1;
	printf("%s: %lu s; %ld orbits a picture, at most %d\n", song_title(&song), (unsigned long)(length / 44100), n ? sum / n : 0, most);
	return 0;
}
