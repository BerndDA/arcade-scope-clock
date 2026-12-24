/* `mod_test SONG.mod`: it plays to its end, in pieces of any size the same, as long as mod_length says; and damaged files
 * read nothing outside themselves (built with the address sanitizer) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mod.h"

#define CHECK(c, ...) do { if (!(c)) { printf("mod_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)
static struct mod m;

int main(int argc, char **argv)
{
	static uint8_t file[0x80000];
	FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);

	CHECK(mod_load(&m, file, size, 44100), "not a song");
	const uint32_t n = mod_length(&m);
	CHECK(n > 44100, "%u samples long", n);
	float *const a = malloc(n * sizeof *a), *const b = malloc(n * sizeof *b), most = (float)m.channels;
	mod_run(&m, a, (int)n);
	CHECK(!m.ended, "it ended before its length");
	float x;
	mod_run(&m, &x, 1);
	CHECK(m.ended, "it goes on after its length");
	mod_load(&m, file, size, 44100);
	srand(1);
	for (uint32_t i = 0; i < n;) {
		uint32_t k = 1 + (uint32_t)rand() % 700;
		if (k > n - i) k = n - i;
		mod_run(&m, b + i, (int)k);
		float w[16];
		for (int c = 0; c < m.channels; c++) {
			mod_look(&m, c, w, 16, 800.0f);
			for (int j = 0; j < 16; j++) CHECK(fabsf(w[j]) <= 1.0f, "the picture: %f", (double)w[j]);
		}
		i += k;
	}
	CHECK(!memcmp(a, b, n * sizeof *a), "in other pieces it sounds different");
	for (uint32_t i = 0; i < n; i++) CHECK(fabsf(a[i]) <= most, "%f at %u", (double)a[i], i);

	int played = 0;
	for (int r = 0; r < 3000; r++) {
		size_t s = r % 3 ? size : (size_t)rand() % size;
		uint8_t *const bad = malloc(s ? s : 1);         /* its own size: the sanitizer sees a byte too far */
		memcpy(bad, file, s);
		for (int k = rand() % 40; k-- && s;) bad[(size_t)rand() % (r % 2 ? s : s < 1084 ? s : 1084)] = (uint8_t)rand();
		if (mod_load(&m, bad, s, 32000)) {
			played++;
			if (r % 16 == 1) mod_length(&m);
			for (int k = 0; k < 60; k++) {
				float o[512], w[16];
				m.next_order = rand() % 4 ? m.next_order : rand() % m.orders;
				mod_run(&m, o, 512);
				for (int c = 0; c < m.channels; c++) { mod_look(&m, c, w, 16, 700.0f); mod_cell(&m, m.row, c); }
				for (int i = 0; i < 512; i++) CHECK(fabsf(o[i]) <= (float)m.channels, "damaged: %f", (double)o[i]);
			}
		}
		free(bad);
	}
	printf("mod_test: %s, %d channels, %.1f s; %d damaged files played\n", argv[1], m.channels, (double)n / 44100.0, played);
	return 0;
}
