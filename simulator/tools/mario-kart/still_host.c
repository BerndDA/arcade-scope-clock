/*
 * One frame's strokes from a RAM image: still_host RAM wide(0|1) camera's seven numbers; to stdout the number of
 * shapes and the shapes, to stderr the track's figures and how far our projection is off the DSP-1's
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smklines.h"

int main(int argc, char **argv)
{
	static uint8_t ram[0x20000];
	static struct smk_track t;
	static struct smk_shape s[SMK_SHAPES];
	int16_t cam[7];
	FILE *f = argc == 10 ? fopen(argv[1], "rb") : NULL;
	if (!f || fread(ram, 1, sizeof ram, f) != sizeof ram) return 1;
	fclose(f);
	for (int k = 0; k < 7; k++) cam[k] = (int16_t)atoi(argv[3 + k]);
	const bool ok = smk_trace(&t, ram + 0x10000, ram + 0xB00);
	struct smk_kart k[8];
	smk_karts(k, ram, cam);
	struct smk_view v;
	smk_look(&v, cam);
	int32_t n = smk_draw(&t, &v, k, 8, atoi(argv[2]) != 0, s, SMK_SHAPES);
	fprintf(stderr, "track: %d lines, %d points%s; ", t.n, t.verts, ok ? "" : ", too much");
	fwrite(&n, 4, 1, stdout);
	fwrite(s, sizeof *s, (size_t)n, stdout);
	return 0;
}
