/* `four_test IN4.xmc IN8.xmc ...`: they sound the same, to the bit; and so does the picture's wave */
#include <stdio.h>
#include <string.h>

#include "xmc.h"

static uint8_t file[2][0x200000];
static struct xmc m[2];

int main(int argc, char **argv)
{
	for (int s = 1; s + 1 < argc; s += 2) {
		for (int k = 0; k < 2; k++) {
			FILE *f = fopen(argv[s + k], "rb");
			if (!f) return 2;
			const size_t n = fread(file[k], 1, sizeof file[k], f);
			fclose(f);
			if (!xmc_load(&m[k], file[k], n, 44100)) { printf("four_test: %s: not a song\n", argv[s + k]); return 1; }
		}
		int waves = 0;
		while (m[0].played < m[0].length + 88200) {
			float a[2][777], w[2][19];
			for (int k = 0; k < 2; k++) xmc_run(&m[k], a[k], 777);
			const int c = waves++ % m[0].channels;
			for (int k = 0; k < 2; k++) xmc_look(&m[k], c, w[k], 19, 350.0f);
			if (memcmp(a[0], a[1], sizeof a[0]) || memcmp(w[0], w[1], sizeof w[0])) {
				printf("four_test: %s: another sound at %.2f s\n", argv[s], (double)m[0].played / 44100.0);
				return 1;
			}
		}
	}
	printf("four_test: %d songs with samples in 4 bits sound as with the same in 8\n", (argc - 1) / 2);
	return 0;
}
