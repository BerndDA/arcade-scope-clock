/* The Pico's scenes on the Mac: `scene rom tracks out wide FRAME ... -- KEYS ...`: each frame's strokes to out: the
 * frame, how many, the strokes; each frame before is drawn, too, as on the Pico (sparks and the like count them) */
#include "host.h"
#include "scene.h"
#define fz_tracks fz_tracks_const   /* here they are read from the file */
#include "tracks.h"
#undef fz_tracks
struct fz_track fz_tracks[FZ_COURSES];

int main(int argc, char **argv)
{
	static struct fz_shape s[FZ_SHAPES];
	if (argc < 7) return 2;
	host_load(argv[1], rom, 0x80000);
	host_load(argv[2], fz_tracks, sizeof fz_tracks);
	FILE *o = fopen(argv[3], "wb");
	const bool wide = argv[4][0] == '1';
	int shots = 5, last = 0, most = 0;
	while (shots < argc && strcmp(argv[shots], "--")) { const int f = atoi(argv[shots++]); if (f > last) last = f; }
	host_on();
	for (int n = 1; o && n <= last; n++) {
		con_frame(&c, host_keys(n, argv + shots + 1, argc - shots - 1));
		const int k = scene_draw(&c, wide, s, FZ_SHAPES);
		if (k > most) most = k;
		for (int i = 5; i < shots; i++) if (atoi(argv[i]) == n) {
			fwrite(&n, 4, 1, o);
			fwrite(&k, 4, 1, o);
			fwrite(s, sizeof s[0], (size_t)k, o);
			printf("%d: screen %02x %02x, %s, %d strokes\n", n, ram[0x54], ram[0x55], scene_race(&c) ? "race" : "no race", k);
		}
	}
	printf("at most %d strokes\n", most);
	return !o || fclose(o);
}
