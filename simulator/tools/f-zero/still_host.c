/* One frame's strokes from fz_host's files: still_host DIR/N wide(0|1) FRAME; to stdout the number of shapes and the shapes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fzmenus.h"

static uint8_t ram[0x20000];
static uint16_t color[256];

static int load(const char *name, const char *ext, void *p, size_t n)
{
	char s[1024];
	snprintf(s, sizeof s, "%s.%s", name, ext);
	FILE *f = fopen(s, "rb");
	const int ok = f && fread(p, 1, n, f) == n;
	if (f) fclose(f);
	return ok;
}

int main(int argc, char **argv)
{
	static struct fz_track t;
	static struct fz_shape s[FZ_SHAPES];
	if (argc < 3 || !load(argv[1], "ram", ram, sizeof ram) || !load(argv[1], "cgram", color, sizeof color)) return 1;
	const bool ok = fz_trace(&t, ram);
	/* For what counts frames itself, or sees a change: the car breaking, sparks. The frame before, if it is there */
	static uint8_t before[sizeof ram];
	char last[1024];
	const char *slash = strrchr(argv[1], '/');
	if (slash) snprintf(last, sizeof last, "%.*s/%d", (int)(slash - argv[1]), argv[1], atoi(slash + 1) - 1);
	if (!slash || !load(last, "ram", before, sizeof before)) memcpy(before, ram, sizeof ram);
	for (int i = 0; i < 11; i++) fz_picture(&t, before, color, 0, true, s, FZ_SHAPES);
	const int32_t n = fz_picture(&t, ram, color, argc > 3 ? (unsigned)atoi(argv[3]) : 0, argv[2][0] == '1', s, FZ_SHAPES);
	fprintf(stderr, "track: %d lines, %d points%s; ", t.n, t.verts, ok ? "" : ", too much");
	fwrite(&n, 4, 1, stdout);
	fwrite(s, sizeof *s, (size_t)n, stdout);
	return 0;
}
