/* The Pico's scenes on the Mac: `scene rom ipl tracks out wide FRAME ... [-- KEYS ...]`: each frame's strokes to out: the frame, how many,
 * the strokes. KEYS as scenes.js has them; without: test/game.h's run */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "scene.h"
#define kart_tracks kart_tracks_const   /* here they are read from the file */
#include "tracks.h"
#undef kart_tracks
struct smk_track kart_tracks[KART_TRACKS];

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
static struct console c;

static void load(const char *name, void *p, size_t n)
{
	FILE *f = fopen(name, "rb");
	if (!f || fread(p, 1, n, f) != n) { perror(name); exit(2); }
	fclose(f);
}
int main(int argc, char **argv)
{
	static struct smk_shape s[SMK_SHAPES];
	if (argc < 7) return 2;
	load(argv[1], rom, 0x80000);
	load(argv[2], ipl, 64);
	load(argv[3], kart_tracks, sizeof kart_tracks);
	FILE *o = fopen(argv[4], "wb");
	const bool wide = argv[5][0] == '1';
	int shots = 6, last = 0, most = 0;
	while (shots < argc && strcmp(argv[shots], "--")) { const int f = atoi(argv[shots++]); if (f > last) last = f; }
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	uint16_t pad = 0;
	for (int n = 1; n <= last; n++) {
		if (shots == argc) pad = keys(n);
		for (int i = shots + 1; i < argc; i++) {
			static const char KEYS[] = "BYsSudlrAXLR";
			const char *w = strpbrk(argv[i], ":=");
			unsigned to, val;
			if (!w || atoi(argv[i]) != n) continue;
			if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < 0x20000) ram[to] = (uint8_t)val; continue; }
			pad = 0;
			for (int b = 0; b < 12; b++) if (strchr(w + 1, KEYS[b])) pad |= (uint16_t)(0x8000 >> b);
		}
		con_frame(&c, pad);
		scene_frame(&c);
		const int k = scene_draw(&c, wide, s, SMK_SHAPES);
		if (k > most) most = k;
		for (int i = 6; i < shots; i++) if (atoi(argv[i]) == n) {
			fwrite(&n, 4, 1, o);
			fwrite(&k, 4, 1, o);
			fwrite(s, sizeof s[0], (size_t)k, o);
			printf("%d: screen %02x, %s, %d strokes\n", n, ram[0x36], scene_race() ? "race" : "no race", k);
		}
	}
	printf("at most %d strokes\n", most);
	return fclose(o);
}
