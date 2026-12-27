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
	static uint16_t vram[0x8000], color[256];   /* beside the RAM: .vram, .cgram */
	char name[1024];
	snprintf(name, sizeof name, "%.*s.vram", (int)strlen(argv[1]) - 4, argv[1]);
	if (!(f = fopen(name, "rb")) || fread(vram, 1, sizeof vram, f) != sizeof vram) return 1;
	fclose(f);
	snprintf(name, sizeof name, "%.*s.cgram", (int)strlen(argv[1]) - 4, argv[1]);
	if (!(f = fopen(name, "rb")) || fread(color, 1, sizeof color, f) != sizeof color) return 1;
	fclose(f);
	for (int k = 0; k < 7; k++) cam[k] = (int16_t)atoi(argv[3 + k]);
	const bool ok = smk_trace(&t, ram + 0x10000, ram + 0xB00, vram, color);
	smk_map_by_hand(&t, ram[0x124]);
	struct smk_kart k[SMK_KARTS];
	const int nk = smk_karts(k, ram, cam);
	struct smk_view v;
	smk_look(&v, cam);
	struct smk_status st;
	smk_status(&st, k, ram);
	int32_t n = smk_draw(&t, &v, k, nk, &st, atoi(argv[2]) != 0, s, SMK_SHAPES);
	fprintf(stderr, "track: %d lines, %d points%s; ", t.n, t.verts, ok ? "" : ", too much");
	fwrite(&n, 4, 1, stdout);
	fwrite(s, sizeof *s, (size_t)n, stdout);
	return 0;
}
