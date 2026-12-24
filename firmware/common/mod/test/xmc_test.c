/* `xmc_test SONG.xmc`: in pieces of any size it sounds the same, over its end, too; and damaged files read nothing outside
 * themselves (built with the address sanitizer) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "song.h"

#define CHECK(c, ...) do { if (!(c)) { printf("xmc_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)
static struct song m;
static struct scope_mod p;

int main(int argc, char **argv)
{
	static uint8_t file[0x80000];
	FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);

	CHECK(song_load(&m, file, size, 44100) && m.xm, "not a song");
	const uint32_t n = song_length(&m) + 44100;
	const float most = 2.0f * (float)song_channels(&m);
	CHECK(n > 2 * 44100, "%u samples long", n);
	float *const a = malloc(n * sizeof *a), *const b = malloc(n * sizeof *b);
	song_run(&m, a, (int)n);
	CHECK(m.xmc.order == 0, "after its length it isn't at its beginning, but at %d/%d", m.xmc.order, m.xmc.row);
	song_load(&m, file, size, 44100);
	srand(1);
	for (uint32_t i = 0; i < n;) {
		uint32_t k = 1 + (uint32_t)rand() % 700;
		if (k > n - i) k = n - i;
		song_run(&m, b + i, (int)k);
		song_picture(&m, &p);
		i += k;
	}
	for (uint32_t i = 0; i < n; i++) CHECK(fabsf(a[i] - b[i]) < 2e-4f, "in other pieces it sounds different: %f, %f at %u", (double)a[i], (double)b[i], i);
	for (uint32_t i = 0; i < n; i++) CHECK(fabsf(a[i]) <= most, "%f at %u", (double)a[i], i);

	int played = 0;
	for (int r = 0; r < 4000; r++) {
		const size_t s = r % 4 ? size : (size_t)rand() % size, head = r % 2 ? s : s < 2500 ? s : 2500;
		uint8_t *const bad = malloc(s ? s : 1);         /* its own size: the sanitizer sees a byte too far */
		memcpy(bad, file, s);
		for (int k = rand() % 30; k-- && s;) bad[(size_t)rand() % head] = (uint8_t)rand();
		if (song_load(&m, bad, s, 32000)) {
			played++;
			for (int k = 0; k < 60; k++) {
				float o[512];
				if (m.xm && !(rand() % 4)) m.xmc.next_order = rand() % m.xmc.orders;
				song_run(&m, o, 512);
				song_picture(&m, &p);
				for (int i = 0; i < 512; i++) CHECK(fabsf(o[i]) <= 4.0f * XMC_CHANNELS, "damaged: %f", (double)o[i]);
			}
		}
		free(bad);
	}
	printf("xmc_test: %s, %d channels, %.1f s; %d damaged files played\n", argv[1], p.channels, (double)n / 44100.0 - 1.0, played);
	return 0;
}
