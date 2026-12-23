/* salbum.c: `album ALBUM file.spc ...`: each song out of the album the same as from its file */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../salbum.h"
#include "../slink.h"

static uint8_t file[0x20000], ram[2][0x10004];
static struct stune s[2];
static uint32_t sum[2];
static int which;
static void out(uint32_t t, uint8_t adr, uint8_t val) { sum[which] = (sum[which] ^ (t << 16 ^ (uint32_t)adr << 8 ^ val)) * 16777619u; }

int main(int argc, char **argv)
{
	static uint8_t album[8 << 20];
	FILE *f = argc > 2 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const size_t size = fread(album, 1, sizeof album, f);
	fclose(f);
	if (salbum_songs(album, size) != argc - 2 || salbum_songs(album, size - 1) || salbum_load(&s[0], album, size, argc - 2, ram[0])) { printf("album: wrong number\n"); return 1; }
	for (int i = 0; i < argc - 2; i++) {
		f = fopen(argv[i + 2], "rb");
		if (!f) return 2;
		const size_t n = fread(file, 1, sizeof file, f);
		fclose(f);
		memset(ram, 0, sizeof ram);
		bool ok = stune_load(&s[0], file, n, ram[0]) && salbum_load(&s[1], album, size, i, ram[1]) && !memcmp(ram[0], ram[1], sizeof ram[0]);
		ok = ok && !strcmp(s[0].title, s[1].title) && s[0].seconds == s[1].seconds;
		for (which = 0; ok && which < 2; which++) {
			sum[which] = 0;
			s[which].out = out;
			stune_registers(&s[which]);
			stune_run(&s[which], 5 * 32000);
		}
		if (!ok || sum[0] != sum[1]) { printf("album: %s differs\n", argv[i + 2]); return 1; }
	}
	printf("album: %d songs the same as from their files, %u instead of %u KB\n", argc - 2, (unsigned)(size >> 10), (argc - 2) * 65u);
	return 0;
}
