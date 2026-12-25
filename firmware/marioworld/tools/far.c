/* The game's backgrounds as lines, for the flash (smwlines.h, smw_far_file): each of its 512 rooms loaded in our console,
 * the way the game goes from one room into another, and what is far behind there followed as on the Mac:
 * `far rom.sfc out.bin` */
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "host.h"
#include "smwlines.h"

#define ROOMS 512
struct found { struct smw_far is; int state; struct smw_seg s[SMW_FAR_SEGS]; };   /* 0 not loaded, 1 nothing behind, 2 lines */

static void into_level(void)
{
	for (int f = 1; ram[0x100] != 0x14 && f < 900; f++) { host_pad = f >= 6 && f < 16 ? 0x8000 : 0; con_frame(&c, host_pad); }
	for (int i = 0; i < 20; i++) con_frame(&c, 0);
}
static void room(int n, struct found *o)
{
	memset(ram + 0x19B8, n & 255, 32);   /* where each screen's exit leads to; the ninth bit is the map's half one came from */
	memset(ram + 0x19D8, 4, 32);
	ram[0x141A] = 1;
	ram[0x100] = 0x0F;
	for (int f = 0, in = 0; f < 900 && in < 10; f++) { con_frame(&c, 0); in += ram[0x100] == 0x14; }
	if (ram[0x100] != 0x14) return;
	o->state = 1;
	if (!smw_far_is(ram, &o->is)) return;
	o->is.n = (uint32_t)smw_far_trace(&(struct smw_src){rom, ram, (const uint16_t *)(const void *)vram, (const uint16_t *)(const void *)c.cg}, o->s);
	o->state = 2;
}

int main(int argc, char **argv)
{
	static struct smw_far entry[ROOMS];
	static struct smw_seg line[ROOMS * SMW_FAR_SEGS / 4];
	if (argc < 3) return 2;
	host_load(argv[1], rom, 0x80000);
	struct found *f = mmap(NULL, ROOMS * sizeof *f, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	if (f == MAP_FAILED) return 2;
	const int cpus = (int)sysconf(_SC_NPROCESSORS_ONLN);
	int running = 0, bad = 0, st;
	for (int half = 0; half < 2; half++) {
		host_on();
		host_map();
		way_place(ram, half ? 0x28 : 0x15);
		into_level();
		for (int n = 0; n < 256; n++) {
			while (running >= (cpus > 3 ? cpus - 2 : 1)) { wait(&st); running--; bad |= st; }
			if (!fork()) { room(n, &f[256 * half + n]); _exit(0); }
			running++;
		}
		while (running) { wait(&st); running--; bad |= st; }
	}
	uint32_t n = 0, at = 0;
	int none = 0;
	for (int i = 0; i < ROOMS; i++) {
		if (!f[i].state) { fprintf(stderr, "room %03x didn't load\n", i); bad = 1; }
		if (f[i].state != 2) { none++; continue; }
		bool had = false;
		for (uint32_t k = 0; k < n; k++) had |= entry[k].from == f[i].is.from && entry[k].back == f[i].is.back && entry[k].tiles == f[i].is.tiles && entry[k].colours == f[i].is.colours;
		if (had) continue;
		uint32_t same = 0;   /* the same lines under another sky: once */
		while (same < n && (entry[same].n != f[i].is.n || memcmp(line + entry[same].at, f[i].s, f[i].is.n * sizeof *line))) same++;
		entry[n] = f[i].is;
		entry[n].at = same < n ? entry[same].at : at;
		if (same == n) { memcpy(line + at, f[i].s, f[i].is.n * sizeof *line); at += f[i].is.n; }
		n++;
	}
	FILE *o = fopen(argv[2], "wb");
	if (!o || fwrite(&n, 4, 1, o) != 1 || fwrite(entry, sizeof *entry, n, o) != n || fwrite(line, sizeof *line, at, o) != at || fclose(o)) { perror(argv[2]); return 1; }
	printf("%u backgrounds, %u lines, %zu bytes; %d rooms have none\n", n, at, 4 + n * sizeof *entry + at * sizeof *line, none);
	return bad ? 1 : 0;
}
