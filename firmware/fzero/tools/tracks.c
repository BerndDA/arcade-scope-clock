/* The game's fifteen courses as lines, for the flash: each one's race started in our console (the first race, with that
 * course's number put into the RAM while it is loaded), then traced as on the Mac: `tracks rom.sfc out.bin KEYS ...`,
 * the keys into a Grand Prix (scenes.js) */
#include "host.h"
#include "tracks.h"

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	host_load(argv[1], rom, 0x80000);
	FILE *o = fopen(argv[2], "wb");
	int bad = !o;
	for (int k = 0; o && k < FZ_COURSES; k++) {
		static struct fz_track t;
		host_on();
		for (int i = 1; i <= 1700; i++) {
			const uint16_t pad = host_keys(i, argv + 3, argc - 3);
			if (i >= 1024 && i <= 1110) ram[0x53] = (uint8_t)k;
			con_frame(&c, pad);
		}
		memset(&t, 0, sizeof t);
		const bool ok = ram[0x53] == k && ram[0x54] == 2 && ram[0x55] == 3 && fz_trace(&t, ram);
		int n[FZ_KINDS] = {0};
		for (int i = 0; i < t.n; i++) n[t.line[i].kind]++;
		printf("course %2d: %3d lines, %4d points (edge %d jump %d dash %d mine %d start %d pit %d hole %d rough %d ice %d)%s\n", k, t.n, t.verts,
		       n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], n[8], ok ? "" : "  FAILED");
		bad += !ok;
		fwrite(&t, 1, sizeof t, o);
	}
	return (o && fclose(o)) || bad;
}
