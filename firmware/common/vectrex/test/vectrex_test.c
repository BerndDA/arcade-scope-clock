/*
 * The Vectrex core on the Mac: the BIOS (and a cartridge) for some seconds, what each frame draws, how long
 * it takes, the sound. With SVG=dir pictures of some frames (the beam's lines, brightness by intensity).
 * DIGEST=file writes a hash of every frame (its lines, the sound, the PC), REF=file compares with one and
 * names the first frame that differs (to keep the output the same while the core gets faster). LINES=file writes
 * every frame's lines, LREF=file compares with one: the sound and the PC the same, the lines within TOL units
 * (default 8, of the 41000 high screen). ASYNC=1 runs the analog side in a thread of its own (vx_analog, as the
 * controller's core 1), waiting for it after every frame.
 *   vectrex_test BIOS [CART] [SECONDS]
 * The ROMs aren't in the repo: the BIOS from your own Vectrex or its free release.
 */
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ay2sid.h"
#include "vectrex.h"

#define LINES_MAX 1500

static struct vx_line lines[2 * LINES_MAX];

static uint8_t *load(const char *path, uint32_t *size, uint32_t max)
{
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(1); }
	uint8_t *b = calloc(1, max);
	*size = (uint32_t)fread(b, 1, max, f);
	fclose(f);
	return b;
}

static uint64_t fnv(uint64_t h, const void *p, size_t n)
{
	const uint8_t *b = p;
	for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001b3ull;
	return h;
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void svg(const char *dir, int frame, const struct vx_line *l, int n)
{
	char path[512];
	snprintf(path, sizeof path, "%s/frame-%04d.svg", dir, frame);
	FILE *f = fopen(path, "w");
	if (!f) { perror(path); return; }
	fprintf(f, "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-17500 -21000 35000 42000' width='500' height='600'>\n"
	           "<rect x='-17500' y='-21000' width='35000' height='42000' fill='black'/>\n");
	for (int i = 0; i < n; i++) {
		float o = (float)l[i].z / 127.0f;
		if (l[i].x0 == l[i].x1 && l[i].y0 == l[i].y1)
			fprintf(f, "<circle cx='%d' cy='%d' r='90' fill='#8f8' fill-opacity='%.2f'/>\n", l[i].x0, -l[i].y0, (double)o);
		else
			fprintf(f, "<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='%s' stroke-width='90' stroke-opacity='%.2f' stroke-linecap='round'/>\n",
			        l[i].x0, -l[i].y0, l[i].x1, -l[i].y1, l[i].flags & VX_LINE_TEXT ? "#ff8" : "#8f8", (double)o);
	}
	fprintf(f, "</svg>\n");
	fclose(f);
}

static atomic_int analog_stop;

static void *analog_thread(void *arg)
{
	(void)arg;
	while (!atomic_load(&analog_stop)) vx_analog();
	return NULL;
}

/* SIDOUT=file: the AY as SID writes (ay2sid), one a line: the cycle, the register, the value */
static FILE *sidf;
static void sid_emit(void *ctx, uint32_t at, uint8_t reg, uint8_t val)
{
	(void)ctx;
	if (sidf) fprintf(sidf, "%u %02x %02x\n", at, reg, val);
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: vectrex_test BIOS [CART] [SECONDS]\n");
		return 2;
	}
	uint32_t bios_size, cart_size = 0;
	uint8_t *bios = load(argv[1], &bios_size, 8192), *cart = NULL;
	if (bios_size != 8192) { fprintf(stderr, "%s: %u bytes, a BIOS has 8192\n", argv[1], bios_size); return 1; }
	if (argc > 2 && argv[2][0]) cart = load(argv[2], &cart_size, 65536);
	int seconds = argc > 3 ? atoi(argv[3]) : 60;
	const char *dir = getenv("SVG"), *dg = getenv("DIGEST"), *rf = getenv("REF");
	FILE *dgf = dg && *dg ? fopen(dg, "w") : NULL, *rff = rf && *rf ? fopen(rf, "r") : NULL;
	int differ = -1;
	const char *ln = getenv("LINES"), *lr = getenv("LREF"), *tl = getenv("TOL");
	FILE *lnf = ln && *ln ? fopen(ln, "w") : NULL, *lrf = lr && *lr ? fopen(lr, "r") : NULL;
	const int tol = tl && *tl ? atoi(tl) : 8;
	long l_frames_off = 0, l_count_off = 0, l_same_sound = 1, l_lines = 0, l_far = 0;
	int l_worst = 0, l_first = -1;
	if (dir && !dir[0]) dir = NULL;

	const char *as = getenv("ASYNC");
	const bool async = as && *as && *as != '0';
	struct vx_setup s = { bios, cart, cart_size, lines, LINES_MAX, 22050, async };
	vx_init(&s);
	static struct ay2sid sid;
	const char *so = getenv("SIDOUT");
	unsigned long dac_max = 0, dac_sum = 0;
	if (so && *so) {
		sidf = fopen(so, "w");
		ay2sid_init(&sid, 985248u, sid_emit, NULL, vx_cycle());
	}
	const char *ro = getenv("RAWOUT");   /* RAWOUT=file: the AY's own sound, 16 bits at 22050 Hz */
	FILE *raw = ro && *ro ? fopen(ro, "wb") : NULL;
	pthread_t th;
	if (async) pthread_create(&th, NULL, analog_thread, NULL);

	static float snd[4096];
	double t0 = now(), worst = 0, level = 0;
	long nsnd = 0, frames = 0, lines_sum = 0, lines_max = 0, text = 0, dots = 0, dropped = 0;
	int ticks = seconds * 50;
	for (int k = 0; k < ticks; k++) {
		/* the buttons now and then, as a player would (Mine Storm starts on any; 4 fires) */
		uint8_t b = (k > 300 && k % 100 < 5) ? 0x08 : (k % 150 == 0 ? 0x0f : 0);
		uint8_t x = (uint8_t)((k / 50) % 4 == 1 ? 255 : (k / 50) % 4 == 3 ? 0 : 128);
		{   /* PRESS=200,250: button 4 for 5 frames at those frames, nothing else */
			static const char *pr;
			if (!k) pr = getenv("PRESS");
			if (pr && *pr) {
				b = 0;
				x = 128;
				for (const char *q = pr; *q;) {
					int f = atoi(q);
					if (k >= f && k < f + 5) b = 0x08;
					while (*q && *q != ',') q++;
					if (*q) q++;
				}
			}
		}
		vx_input(b, x, 128, 128, 128);
		double a = now();
		vx_run(VX_FRAME);
		if (async) {   /* (the frame as the analog side finishes it: the same as without a thread) */
			while (vx_analog_behind()) {}
			vx_frame_hold();
		}
		double d = now() - a;
		if (d > worst && k > 5) worst = d;
		{   /* PERSEC=1: each second's time a frame, the lines, the PC (to find the heavy parts) */
			static double sec;
			static const char *ps;
			if (!k) ps = getenv("PERSEC");
			sec += d;
			if (ps && *ps == '1' && k % 50 == 49) {
				int nl0;
				vx_frame(&nl0);
				static uint32_t fr_last;
				struct vx_stats fs;
				vx_get_stats(&fs);
				printf("%3d s: %.3f ms a frame, %d lines, PC %04X, %u frames of its own\n", k / 50, sec * 1000.0 / 50, nl0, vx_pc(),
				       (unsigned)(fs.frames - fr_last));
				fr_last = fs.frames;
				sec = 0;
			}
		}
		if (sidf) {
			struct vx_psg_write pw[64];
			int m;
			while ((m = vx_psg_writes(pw, 64)) > 0)
				for (int i = 0; i < m; i++) ay2sid_write(&sid, pw[i].reg, pw[i].val, pw[i].at);
			ay2sid_tick(&sid, vx_cycle());
			const unsigned long dc = vx_dac_changes();
			dac_sum += dc;
			if (dc > dac_max) dac_max = dc;
		}
		int n = vx_audio(snd, 4096);
		uint64_t h = fnv(0xcbf29ce484222325ull, snd, (size_t)n * sizeof snd[0]);
		if (raw) for (int i = 0; i < n; i++) { int16_t v = (int16_t)(snd[i] * 32767.0f); fwrite(&v, 2, 1, raw); }
		for (int i = 0; i < n; i++) level += (double)(snd[i] * snd[i]);
		nsnd += n;
		int nl;
		const struct vx_line *l = vx_frame(&nl);
		for (int i = 0; i < nl; i++) {   /* (not the text flag: only a hint for the picture) */
			struct vx_line c = l[i];
			c.flags = 0;
			h = fnv(h, &c, sizeof c);
		}
		h = fnv(h, &nl, sizeof nl);
		unsigned pc = vx_pc();
		h = fnv(h, &pc, sizeof pc);
		if (dgf) fprintf(dgf, "%d %016llx\n", k, (unsigned long long)h);
		{   /* the sound and the PC: their own hash */
			uint64_t hs = fnv(0xcbf29ce484222325ull, snd, (size_t)n * sizeof snd[0]);
			hs = fnv(hs, &pc, sizeof pc);
			if (lnf) {
				fprintf(lnf, "F %d %d %016llx\n", k, nl, (unsigned long long)hs);
				for (int i = 0; i < nl; i++) fprintf(lnf, "%d %d %d %d %d\n", l[i].x0, l[i].y0, l[i].x1, l[i].y1, l[i].z);
			}
			if (lrf) {
				int rk, rn, off = 0;
				unsigned long long rh;
				if (fscanf(lrf, " F %d %d %llx", &rk, &rn, &rh) != 3) { rn = 0; rh = 0; }
				if (rh != hs) l_same_sound = 0;
				if (rn != nl) { l_count_off++; off = 1; }
				for (int i = 0; i < rn; i++) {
					int a, b, c, d, z;
					if (fscanf(lrf, "%d %d %d %d %d", &a, &b, &c, &d, &z) != 5) break;
					if (i >= nl) continue;
					int e = abs(a - l[i].x0);
					if (abs(b - l[i].y0) > e) e = abs(b - l[i].y0);
					if (abs(c - l[i].x1) > e) e = abs(c - l[i].x1);
					if (abs(d - l[i].y1) > e) e = abs(d - l[i].y1);
					if (z != l[i].z) e = 1 << 20;
					l_lines++;
					if (e > tol) { l_far++; off = 1; }
					else if (e > l_worst) l_worst = e;
				}
				if (off) { l_frames_off++; if (l_first < 0) l_first = k; }
			}
		}
		if (rff && differ < 0) {
			int rk;
			unsigned long long rh;
			if (fscanf(rff, "%d %llx", &rk, &rh) != 2 || rh != h) differ = k;
		}
		frames++;
		lines_sum += nl;
		if (nl > lines_max) lines_max = nl;
		dropped += vx_frame_dropped();
		for (int i = 0; i < nl; i++) {
			if (l[i].flags & VX_LINE_TEXT) text++;
			if (l[i].x0 == l[i].x1 && l[i].y0 == l[i].y1) dots++;
		}
		if (dir && (k % 50 == 0 || k == 120 || k == 400)) svg(dir, k, l, nl);
		if (async) vx_frame_release();
	}
	if (async) { atomic_store(&analog_stop, 1); pthread_join(th, NULL); }
	double t = now() - t0;
	struct vx_stats st;
	vx_get_stats(&st);
	printf("%d s of Vectrex (%lu frames of its own) in %.2f s: %.3f ms a frame, worst %.3f ms; the analog side at rest %.0f %% of the cycles\n",
	       seconds, (unsigned long)st.frames, t, t * 1e3 / ticks, worst * 1e3, 100.0 * (double)st.quiet / (double)st.cycles);
	printf("lines a frame: %.1f on average, %ld at most (%.1f of them raster text, %.1f dots), %ld dropped; %lu unknown opcodes; PC %04X\n",
	       (double)lines_sum / (double)frames, lines_max, (double)text / (double)frames, (double)dots / (double)frames, dropped, st.bad_ops, vx_pc());
	printf("sound: %ld samples (%.0f a second), rms %.3f\n", nsnd, (double)nsnd / seconds, nsnd ? sqrt(level / (double)nsnd) : 0.0);
	if (raw) fclose(raw);
	if (sidf) {
		fclose(sidf);
		printf("SID: %lu writes (%.0f a second); the DAC on the sound line changed %.1f times a frame, at most %lu\n", (unsigned long)sid.writes,
		       (double)sid.writes / seconds, (double)dac_sum / ticks, dac_max);
	}
	if (dgf) fclose(dgf);
	if (lnf) fclose(lnf);
	if (lrf) {
		fclose(lrf);
		printf("against %s: sound and PC %s; %ld frames with other lines (the first %d), %ld with another count; %ld of %ld lines further than %d, the others at most %d off\n",
		       lr, l_same_sound ? "the same" : "DIFFER", l_frames_off, l_first, l_count_off, l_far, l_lines, tol, l_worst);
		if (!l_same_sound) { printf("FAIL: the sound or the 6809 differ\n"); return 1; }
	}
	if (rff) {
		fclose(rff);
		if (differ >= 0) { printf("FAIL: differs from %s from frame %d on\n", rf, differ); return 1; }
		printf("the same as %s, all %d frames\n", rf, ticks);
	}
	/* the BIOS keeps to 50 frames a second; a game may take longer for one (Hyperchase: about 40 in play, as in
	   Vectrex_EMU's own test) */
	if (st.frames < (uint32_t)ticks * 9 / 10) {
		if (!cart) { printf("FAIL: too few frames\n"); return 1; }
		printf("the game: %.1f frames of its own a second\n", (double)st.frames / seconds);
	}
	if (lines_sum / frames < 5) { printf("FAIL: nothing drawn\n"); return 1; }
	if (st.bad_ops) { printf("FAIL: the 6809 ran into unknown opcodes\n"); return 1; }
	printf("ok\n");
	return 0;
}
