/*
 * One frame's strokes outside the race, or over it, from smk_host's files: menu_host TITLE.ram FRAME.ram wide(0|1) t [camera's
 * seven numbers]; TITLE: a frame of the title, for its letters. To stdout as still_host does
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smkmenus.h"

struct frame { uint8_t ram[0x20000]; uint16_t vram[0x8000], color[256]; struct smk_ppu ppu; };
static bool load(struct frame *q, const char *name)
{
	static const char *const ext[4] = {"ram", "vram", "cgram", "ppu"};
	void *const to[4] = {q->ram, q->vram, q->color, &q->ppu};
	const size_t size[4] = {sizeof q->ram, sizeof q->vram, sizeof q->color, sizeof q->ppu};
	for (int i = 0; i < 4; i++) {
		char s[1024];
		snprintf(s, sizeof s, "%.*s%s", (int)strlen(name) - 3, name, ext[i]);
		FILE *f = fopen(s, "rb");
		if (!f || fread(to[i], 1, size[i], f) != size[i]) { fprintf(stderr, "%s: can't read it\n", s); return false; }
		fclose(f);
	}
	return true;
}

int main(int argc, char **argv)
{
	static struct frame title, q;
	static struct smk_track track;
	static struct smk_shape s[SMK_SHAPES];
	if (argc < 5 || !load(&title, argv[1]) || !load(&q, argv[2])) return 1;
	const bool wide = atoi(argv[3]) != 0;
	const unsigned t = (unsigned)atoi(argv[4]);
	int32_t n;
	smk_learn(title.ram, title.vram, &title.ppu);
	if (q.ram[0x36] == 0x16) smk_guess(q.ram + 0xB00, q.ram + 0x10000, q.vram, q.color);
	if (q.ppu.mode == 7) { smk_trace(&track, q.ram + 0x10000, q.ram + 0xB00, q.vram, q.color); smk_map_by_hand(&track, q.ram[0x124]); }
	if (smk_is_race(q.ram) && argc == 12) {
		int16_t cam[7];
		struct smk_kart k[SMK_KARTS];
		struct smk_view v;
		struct smk_status st;
		for (int i = 0; i < 7; i++) cam[i] = (int16_t)atoi(argv[5 + i]);
		const int nk = smk_karts(k, q.ram, cam);
		smk_look(&v, cam);
		smk_status(&st, k, q.ram);
		smk_over(q.ram, &q.ppu, q.vram, t, wide);
		n = smk_draw(&track, &v, k, nk, &st, wide, s, SMK_SHAPES);
		n = smk_over_end(s, n, SMK_SHAPES);
	} else n = smk_menu(q.ram, &q.ppu, q.vram, &track, t, wide, s, SMK_SHAPES);
	fwrite(&n, 4, 1, stdout);
	fwrite(s, sizeof *s, (size_t)n, stdout);
	return 0;
}
