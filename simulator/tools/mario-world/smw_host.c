/*
 * Super Mario World without a window: smw_host ROM DIR SCENE [SCENE ...]; a SCENE is "NAME FRAMES SHOTS KEYS ..." in one word.
 * All begin where the map waits after a new game's first message (frame MAP); each goes on in a process of its own, so
 * many take not much longer than one. KEYS, counted from there: smwway.h.
 * SHOTS: N,N,... or "-": DIR/NAME-N.ppm the game's picture, .shapes ours, .ram .vram .cgram the memory.
 * To stdout, a line a scene: the most shapes and orbits, our time. A NAME that begins with "0": from power on instead.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "scope.h"
#include "smwlines.h"
#include "smwway.h"
#include "snes.h"

#define MAP 1944
static const char *const START = "600:S 610:- 700:B 710:- 800:B 810:- 1200:B 1210:- 1700:B 1710:-";
static uint8_t rom[1 << 20], pix[512 * 480 * 4];
static Snes *snes;

static void keys(const char *way, int n)
{
	for (const char *k = way; *k; k += strcspn(k, " "), k += strspn(k, " ")) way_word(snes, k, n);
	way_frame(snes);
}

static void dump(const char *dir, const char *name, int f, const char *ext, const void *p, size_t n)
{
	char s[512];
	snprintf(s, sizeof s, "%s/%s-%d.%s", dir, name, f, ext);
	FILE *o = fopen(s, "wb");
	if (!o || fwrite(p, 1, n, o) != n) { perror(s); exit(1); }
	fclose(o);
}

static int orbits(const struct smw_shape *s, int n, bool wide)
{
	static struct scope_dl dl;
	scope_dl_begin(&dl, 0.0f, 0.0f);
	scope_dl_round(&dl, wide ? 0.0f : SCOPE_TUBE_R);
	scope_dl_gain(&dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	for (int i = 0; i < n; i++) {
		dl.bright = s[i].part != SMW_BACK ? 3.0f : s[i].kind == SMW_LINE ? 1.0f : 2.0f;   /* as the clock's VIDEO scene */
		const int k = dl.n;
		if (s[i].kind == SMW_LINE) scope_line(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3]);
		else scope_ellipse(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3], s[i].mask);
		if (s[i].part == SMW_BACK) scope_dl_window_short(&dl, k);
	}
	return scope_dl_orbits(&dl);
}

static void scene(const char *dir, char *what)
{
	static struct smw_shape s[SMW_SHAPES];
	static int16_t snd[2 * 534];
	char *name = strtok(what, " "), *frames = strtok(NULL, " "), *shots = strtok(NULL, " "), *way = strtok(NULL, "");
	const int n = atoi(frames);
	const bool wide = !getenv("SMW_ROUND");
	int most = 0, at = 0, shapes = 0, over = 0;
	double work = 0.0, worst = 0.0;
	for (int f = 1; f <= n; f++) {
		keys(way ? way : "", f);
		snes_runFrame(snes);
		snes_setSamples(snes, snd, 534);
		const struct smw_src src = {rom, snes->ram, snes->ppu->vram, snes->ppu->cgram};
		const clock_t t0 = clock();
		const int k = smw_picture(&src, (unsigned)f, wide, s, SMW_SHAPES);
		const double t = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
		work += t;
		if (t > worst) worst = t;
		const int o = orbits(s, k, wide);
		over += o > 490;
		if (o > most) { most = o; at = f; }
		if (k > shapes) shapes = k;
		bool shot = false;
		for (const char *q = shots; *q; q += strcspn(q, ",") + (q[strcspn(q, ",")] == ',')) shot |= atoi(q) == f;
		if (!shot) continue;
		static uint8_t rgb[256 * 240 * 3];
		char file[512];
		snes_setPixels(snes, pix);
		for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) for (int c = 0; c < 3; c++) rgb[3 * (256 * y + x) + c] = pix[4 * (512 * 2 * y + 2 * x) + 2 - c];
		snprintf(file, sizeof file, "%s/%s-%d.ppm", dir, name, f);
		FILE *p = fopen(file, "wb");
		if (!p) { perror(file); exit(1); }
		fprintf(p, "P6 256 240 255\n");
		fwrite(rgb, 1, sizeof rgb, p);
		fclose(p);
		dump(dir, name, f, "shapes", s, (size_t)k * sizeof *s);
		dump(dir, name, f, "ram", snes->ram, sizeof snes->ram);
		dump(dir, name, f, "vram", snes->ppu->vram, sizeof snes->ppu->vram);
		dump(dir, name, f, "cgram", snes->ppu->cgram, sizeof snes->ppu->cgram);
	}
	printf("%-10s at most %4d shapes, %4d orbits (frame %d), over 490 in %d of %d; %.3f ms each, at most %.2f\n", name, shapes, most, at, over, n, work / n, worst);
}

int main(int argc, char **argv)
{
	FILE *f = argc > 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) { fprintf(stderr, "smw_host ROM DIR SCENE ...\n"); return 1; }
	const int len = (int)fread(rom, 1, sizeof rom, f), cpus = (int)sysconf(_SC_NPROCESSORS_ONLN);
	fclose(f);
	const int out = dup(STDOUT_FILENO);   /* LakeSnes talks on stdout */
	dup2(STDERR_FILENO, STDOUT_FILENO);
	freopen("/dev/null", "w", stdout);
	snes = snes_init();
	if (!snes_loadRom(snes, rom, len)) return 1;
	fflush(stdout);
	dup2(out, STDOUT_FILENO);
	int running = 0, bad = 0, st;
	for (int pass = 0; pass < 2; pass++) {   /* those from power on first */
		if (pass) for (int n = 1; n <= MAP; n++) { keys(START, n); snes_runFrame(snes); }
		for (int i = 3; i < argc; i++) {
			if ((argv[i][0] == '0') == pass) continue;
			while (running >= (cpus > 3 ? cpus - 2 : 1)) { wait(&st); running--; bad |= st; }
			fflush(stdout);
			const pid_t p = fork();
			if (!p) { scene(argv[2], argv[i]); fflush(stdout); _exit(0); }
			running++;
		}
	}
	while (running--) { wait(&st); bad |= st; }
	return bad ? 1 : 0;
}
