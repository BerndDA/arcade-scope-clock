/* The Pico's scenes on the Mac: `scene rom.sfc far.bin out wide FRAMES FRAME,... KEYS ...`: the strokes of the frames named
 * to out: the frame, how many, the strokes. Every frame is drawn, as on the Pico. LATE=N: what the other core does there is
 * ready N frames later. Keys count from the map on; a first "0": from power on */
#include "host.h"
#include "scene.h"

uint32_t smw_far_there[100000];
static void (*todo)(void);
static int late, since;
void later(void (*f)(void)) { if (late) { todo = f; since = 0; } else f(); }

int main(int argc, char **argv)
{
	static struct smw_shape s[SMW_SHAPES];
	if (argc < 7) return 2;
	host_load(argv[1], rom, 0x80000);
	FILE *f = fopen(argv[2], "rb"), *o = fopen(argv[3], "wb");
	if (!f || !o || fread(smw_far_there, 1, sizeof smw_far_there, f) < 1000 || !feof(f)) { fprintf(stderr, "%s, %s?\n", argv[2], argv[3]); return 2; }
	fclose(f);
	const bool wide = argv[4][0] == '1', on = argc > 7 && !strcmp(argv[7], "0");
	const int frames = atoi(argv[5]);
	late = getenv("LATE") ? atoi(getenv("LATE")) : 0;
	int most = 0, empty = 0;
	host_on();
	if (!on) host_map();
	for (int n = 1; n <= frames; n++) {
		host_frame(n, argv + 7 + on, argc - 7 - on);
		if (todo && ++since >= late) { void (*g)(void) = todo; todo = NULL; g(); }
		else if (todo && c.ram[0x100] != 0x14 && c.ram[0x100] != 0x0E && c.ram[0x100] != 7) { void (*g)(void) = todo; todo = NULL; g(); }   /* (there it is waited for) */
		const int k = scene_draw(&c, wide, s, SMW_SHAPES);
		if (k > most) most = k;
		empty += !k && scene_level(&c);
		for (const char *q = argv[6]; *q; q += strcspn(q, ",") + (q[strcspn(q, ",")] == ',')) if (atoi(q) == n) {
			fwrite(&n, 4, 1, o);
			fwrite(&k, 4, 1, o);
			fwrite(s, sizeof s[0], (size_t)k, o);
			printf("%d: mode %02x, level %02x, %d strokes\n", n, ram[0x100], ram[0x13BF], k);
		}
	}
	printf("at most %d strokes, %d empty pictures\n", most, empty);
	return fclose(o);
}
