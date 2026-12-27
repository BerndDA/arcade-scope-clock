/* make check: each act at many times of the day, on the tube and on a scope: it ends, the hands are back at the time and
 * the numerals in their places, no list is too long, nothing is drawn from outside. make stills: pictures, each act in 8 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crazy.h"
#include "script.h"
#include "svg.h"

static struct scope_dl dl;
static struct scope_time at(double s)
{
	const int d = (int)s;
	return (struct scope_time){2026, 12, 28, 1, d / 3600 % 24, d / 60 % 60, d % 60, (float)(s - d), true};
}
static double now;
static int most, bad;
static void frame(struct scope_input in)
{
	now += 0.02;
	const struct scope_time t = at(now);
	crazy_update(0.02f, &t, in);
	scope_dl_begin(&dl, 0.0f, 0.0f);
	crazy_draw(&dl, &t);
	const int n = scope_dl_orbits(&dl);
	if (n > most) most = n;
	if (dl.dropped || n > SCOPE_ORBITS_PER_FRAME) { printf("crazy: act %d at %.2f: %d orbits, %d dropped\n", crazy_now(), now, n, dl.dropped); bad++; }
	for (int h = 0; h < 3; h++) if (!isfinite(crazy_off(h))) { printf("crazy: hand %d is nowhere\n", h); exit(1); }
}


/* ---- the acts: the built-in ones, then files */
static struct { char name[32]; char *text; size_t size; } files[64];
static int nfiles;
static const char *name(int a) { return a < CRAZY_ACTS ? crazy_acts[a].name : files[a - CRAZY_ACTS].name; }
static void starts(int a)
{
	crazy_more(nfiles);
	crazy_act(a);
	if (a >= CRAZY_ACTS) crazy_give(files[a - CRAZY_ACTS].name, files[a - CRAZY_ACTS].text, files[a - CRAZY_ACTS].size);
}
static bool read_file(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f || nfiles == 64) return false;
	char *text = malloc(65536);
	const size_t n = fread(text, 1, 65536, f);
	fclose(f);
	const char *base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	snprintf(files[nfiles].name, sizeof files[0].name, "%.*s", (int)strcspn(base, "."), base);
	files[nfiles].text = text;
	files[nfiles++].size = n;
	return true;
}

static void screen(int which)            /* the tube, a scope */
{
	scope_dl_round(&dl, which ? 0.0f : SCOPE_TUBE_R);
	scope_dl_gain(&dl, which ? SCOPE_FIT_GAIN : 1.0f, which ? SCOPE_FIT_GAIN : 1.0f);
	scope_dl_box(&dl, which ? SCOPE_SCREEN_X : 0.0f, which ? SCOPE_SCREEN_Y : 0.0f);
}

/* One act at many times of the day: it ends, everything is in its place afterwards, no mistake. True: fine */
static bool check(int a, int times)
{
	const struct scope_input none = {0};
	const int was = bad;
	int steps = 0, bytes = 0, longest = 0;
	most = 0;
	for (int i = 0; i < times && bad < was + 5; i++) {
		screen(i & 1);
		now = (double)(scope_rand() % 86000u);
		crazy_reset();
		for (int k = 0; k < 100; k++) frame(none);
		starts(a);
		int n = 0, s, b;
		while (crazy_now() == a && n < 2400) { frame(none); n++; }
		if (n > longest) longest = n;
		script_cost(&s, &b);
		if (s > steps) steps = s;
		if (b > bytes) bytes = b;
		if (*crazy_error()) { printf("%s: %s\n", name(a), crazy_error()); bad++; break; }
		if (n >= 2250) { printf("%s: doesn't end (no finish()?)\n", name(a)); bad++; }
		/* what it left: right again before the next can come (3 s), the numerals a little later */
		for (int k = 0; k < 145; k++) frame(none);
		if (fabsf(crazy_off(0)) > 0.16f || fabsf(crazy_off(1)) > 0.12f || fabsf(crazy_off(2)) > 0.16f) { printf("%s: afterwards the hands are %.2f %.2f %.2f off\n", name(a), (double)crazy_off(0), (double)crazy_off(1), (double)crazy_off(2)); bad++; }
		for (int k = 0; k < 300 && crazy_away() && crazy_now() < 0 && crazy_wanted() < 0; k++) frame(none);
		if (crazy_away() && crazy_now() < 0 && crazy_wanted() < 0) { printf("%s: afterwards %d numerals are missing\n", name(a), crazy_away()); bad++; }
	}
	printf("%-10s %s: %4.1f s at most, %3d orbits, %4d steps a frame, %2d KB\n", name(a), bad == was ? "ok" : "NOT OK", longest / 50.0, most, steps, (bytes + 1023) / 1024);
	return bad == was;
}

static bool stills(int a, const char *folder, uint32_t seed)
{
	const struct scope_input none = {0};
	float len = 0.0f;
	scope_dl_round(&dl, SCOPE_TUBE_R);
	scope_dl_gain(&dl, SCOPE_DG7_74A_GAIN_X, SCOPE_DG7_74A_GAIN_X);
	for (int pass = 0; pass < 2; pass++) {
		crazy_reset();
		scope_srand(seed);
		now = 36540.0 + 8.0;                    /* 10:09:08 */
		for (int i = 0; i < 140; i++) frame(none);
		starts(a);
		int n = 0, k = 0;
		for (; crazy_now() == a && n < 2400; n++) {
			frame(none);
			if (!pass || k >= 8 || (float)n < len * ((float)k + 0.5f) / 8.0f) continue;
			char path[200];
			snprintf(path, sizeof path, "%s/%s-%d.svg", folder, name(a), k++);
			if (!svg_list(path, &dl, 400)) return false;
		}
		len = (float)n;
	}
	return true;
}

/* Whatever an act does wrong: it ends, says so, and the clock goes on */
static void broken(void)
{
	static const struct { const char *text, *says; } tries[] = {
		{"function update(dt) while true do end end function draw() end", "too many steps"},
		{"while true do end", "too many steps"},
		{"function update(dt) local s = 'x' while true do s = s .. s end end function draw() end", "memory"},
		{"local a = {} for i = 1, 1e6 do a[i] = {i} end", "memory"},
		{"function f() return 1 + f() end function update(dt) f() end function draw() end", ""},
		{"function update(dt) x.y = 1 end function draw() end", "nil value"},
		{"function update(dt) burst(0 / 0, 1) end function draw() end", "burst: argument 1 is not finite"},
		{"function update(dt) loosen(13) end function draw() end", "loosen: argument 1 is 13"},
		{"function update(dt) sound('trailer') end function draw() end", "no such sound"},
		{"function update(dt) end function draw() loosen(1) end", "only in update"},
		{"function update(dt) circle(0, 0, 1) end function draw() end", "only in draw"},
		{"function update(dt) end function draw() for i = 1, 5000 do line(0, 0, 1, 1) end end", "too much on the picture"},
		{"function update(dt) io.open('x') end function draw() end", "nil value"},
		{"function update(dt) end", "no function draw"},
		{"function update(dt", "near"},
		{"", "no function update"},
		{"\x1bLua compiled", ""},
		{"error = 1 error()", "call"},
		{"function update(dt) push(1, 1e30) set(2, -1e30) release(3, 1e30) shake(1e30, 1e30) lean(1e9, 1e9) stretch(1, 1e9) carry(3, 1e9, 1e9) new_orb(1e9, 0, 1e9, 1e9) end function draw() end", NULL},
	};
	char deep[4000] = "local a = ";
	for (int i = 0; i < 1000; i++) strcat(deep, "(");
	const struct scope_input none = {0};
	const int was = bad;
	for (size_t i = 0; i <= sizeof tries / sizeof tries[0]; i++) {
		const bool last = i == sizeof tries / sizeof tries[0];
		const char *text = last ? deep : tries[i].text, *says = last ? "overflow" : tries[i].says;
		crazy_reset();
		for (int k = 0; k < 50; k++) frame(none);
		crazy_more(1);
		crazy_act(CRAZY_ACTS);
		if (crazy_wanted() != 0) { printf("broken: not wanted\n"); bad++; }
		crazy_give("broken", text, strlen(text));
		for (int k = 0; k < 20; k++) frame(none);
		if (says && (crazy_now() >= 0 || !*crazy_error() || !strstr(crazy_error(), says))) { printf("broken act %d: \"%s\" is not about \"%s\"\n", (int)i, crazy_error(), says); bad++; }
		if (!says && *crazy_error()) { printf("broken act %d: %s\n", (int)i, crazy_error()); bad++; }
		crazy_more(0);
		starts(CRAZY_GIANA);                    /* the next is none the worse for it */
		int n = 0;
		while (crazy_now() == CRAZY_GIANA && n < 1000) { frame(none); n++; }
		if (n < 300 || n >= 1000 || *crazy_error()) { printf("broken act %d: the next one, too: %s\n", (int)i, crazy_error()); bad++; }
	}
	/* one that never comes */
	crazy_reset();
	crazy_more(1);
	crazy_act(CRAZY_ACTS);
	for (int k = 0; k < 5000 && !crazy_count(); k++) frame(none);
	if (!crazy_count()) { printf("broken: still waits\n"); bad++; }
	if (bad == was) printf("broken acts: ok, each ended with its mistake\n");
}

/* crazy_test [FILE.lua ...]: all, and these. --only: just these, more often; --stills FOLDER SEED: pictures of all */
int main(int argc, char **argv)
{
	bool only = false;
	const char *folder = NULL;
	uint32_t seed = 7;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--only")) only = true;
		else if (!strcmp(argv[i], "--stills") && i + 2 < argc) { folder = argv[i + 1]; seed = (uint32_t)atoi(argv[i + 2]); i += 2; }
		else if (!read_file(argv[i])) { printf("%s: can't be read\n", argv[i]); return 1; }
	}
	if (folder) {
		for (int a = only ? CRAZY_ACTS : 0; a < CRAZY_ACTS + nfiles; a++) if (!stills(a, folder, seed)) return 1;
		return 0;
	}
	scope_srand(seed);
	for (int a = only ? CRAZY_ACTS : 0; a < CRAZY_ACTS + nfiles; a++) check(a, only ? 100 : 24);
	if (only) return bad != 0;
	broken();
	/* an hour of it at random, somebody at the buttons, the files as if from the server */
	crazy_reset();
	crazy_more(nfiles);
	int count = 0, last = -1, right = 0, comes = 0;
	unsigned all = 0;
	most = 0;
	for (int i = 0; i < 50 * 3600; i++) {
		const uint32_t r = scope_rand() % 3000;
		frame((struct scope_input){.left = r == 0, .right = r == 1, .fire = r == 2 || r == 3});
		const int w = crazy_wanted();
		if (w < 0) comes = 0;
		else if (++comes == 15) crazy_give(files[w].name, files[w].text, files[w].size);
		if (crazy_count() != last) { last = crazy_count(); count++; if (crazy_now() >= 0) all |= 1u << crazy_now(); }
		right += fabsf(crazy_off(1)) < 0.05f && fabsf(crazy_off(0)) < 0.05f;
	}
	if (all != (1u << (CRAZY_ACTS + nfiles)) - 1) { printf("crazy: acts never seen: %x\n", all); bad++; }
	crazy_sounds(false);
	while (scope_sfx_take() >= 0) {}
	for (int i = 0; i < 3000; i++) frame((struct scope_input){.fire = i % 500 == 0});
	if (scope_sfx_take() >= 0) { printf("crazy: a sound although they are off\n"); bad++; }
	if (!bad) printf("crazy: ok (%d acts in an hour, the time readable %.1f %% of it, at most %d orbits)\n", count, 100.0 * right / (50 * 3600), most);
	return bad != 0;
}
