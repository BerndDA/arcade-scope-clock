/* `xm_same A.xm B.xm`: do both sound the same, sample by sample, from the start to 6 s after the end (libxmp)? For tools/xm.py.
 * A file made by ModPlug it plays by other rules than the one written again, so those always differ */
#include <stdio.h>
#include <stdlib.h>
#include <xmp.h>

int main(int argc, char **argv)
{
	static short b[2][8820];
	xmp_context x[2];
	struct xmp_module_info info;
	if (argc != 3) return 2;
	for (int k = 0; k < 2; k++) {
		x[k] = xmp_create_context();
		if (xmp_load_module(x[k], argv[k + 1])) { printf("%s: won't load\n", argv[k + 1]); return 2; }
		xmp_start_player(x[k], 44100, 0);
	}
	xmp_get_module_info(x[0], &info);
	const int parts = info.seq_data[0].duration / 100 + 60;
	int worst = 0, differ = 0, first = -1, voices = 0;
	for (int p = 0; p < parts; p++) {
		struct xmp_frame_info f;
		for (int k = 0; k < 2; k++) xmp_play_buffer(x[k], b[k], sizeof b[k], 0);
		xmp_get_frame_info(x[0], &f);
		int on = 0, d = 0;
		for (int c = 0; c < info.mod->chn; c++) on += f.channel_info[c].volume > 0 && f.channel_info[c].sample != 255;
		if (on > voices) voices = on;
		for (int i = 0; i < 8820; i++) if (abs(b[0][i] - b[1][i]) > d) d = abs(b[0][i] - b[1][i]);
		if (d > worst) worst = d;
		if (d && first < 0) first = p;
		differ += d > 0;
	}
	printf("%s: %d of %d parts differ, at most %d of 32768%s", argv[1], differ, parts, worst, differ ? "" : ": the same");
	if (differ) printf(", first at %.1f s", first / 10.0);
	printf("; at most %d voices\n", voices);
	return differ > 0;
}
