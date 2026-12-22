/* The eight drivers seen from five sides, for drivers.js: drivers_host SIZE (1: as the player's own kart) */
#include <stdio.h>
#include <stdlib.h>

#include "smklines.h"

int main(int argc, char **argv)
{
	static struct smk_track none;
	static struct smk_shape s[SMK_SHAPES];
	const int16_t in[7] = {2048, 2048, 0, 256, (int16_t)(256.0 * (argc > 1 ? atof(argv[1]) : 1.0)), 0, 13312};
	struct smk_view v;
	smk_look(&v, in);
	for (int d = 0; d < 8; d++) for (int a = 0; a < 5; a++) {
		const struct smk_kart k = {512.0f, 512.0f, 0.0f, (float)a * 0.78539816f, (uint8_t)d, true};
		int32_t n = smk_draw(&none, &v, &k, 1, NULL, false, s, SMK_SHAPES);
		fwrite(&n, 4, 1, stdout);
		fwrite(s, sizeof *s, (size_t)n, stdout);
	}
	return 0;
}
