/* make check: each act at many times of the day, on the tube and on a scope: it ends, the hands are back at the time and
 * the numerals in their places, no list is too long, nothing is drawn from outside. make stills: pictures, each act in 8 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crazy.h"
#include "svg.h"

static struct scope_dl dl;
static const char *const names[CRAZY_ACTS] = {"kart", "giana", "hero", "ember", "ghost", "guard", "shell", "banana", "kiwi", "parade"};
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

int main(int argc, char **argv)
{
	const struct scope_input none = {0};
	scope_srand(argc > 2 ? (uint32_t)atoi(argv[2]) : 7);
	if (argc > 1) {
		scope_dl_round(&dl, SCOPE_TUBE_R);
		scope_dl_gain(&dl, SCOPE_DG7_74A_GAIN_X, SCOPE_DG7_74A_GAIN_X);
		for (int a = 0; a < CRAZY_ACTS; a++) {
			float len = 0.0f;
			for (int pass = 0; pass < 2; pass++) {
				crazy_reset();
				scope_srand(argc > 2 ? (uint32_t)atoi(argv[2]) : 7);
				now = 36540.0 + 8.0;                /* 10:09:08 */
				for (int i = 0; i < 140; i++) frame(none);
				crazy_act(a);
				int n = 0, k = 0;
				for (; crazy_now() == a && n < 2000; n++) {
					frame(none);
					if (pass && k < 8 && (float)n >= len * ((float)k + 0.5f) / 8.0f) {
						char name[120];
						snprintf(name, sizeof name, "%s/%s-%d.svg", argv[1], names[a], k++);
						if (!svg_list(name, &dl, 400)) return 1;
					}
				}
				len = (float)n;
			}
		}
		return 0;
	}
	for (int screen = 0; screen < 2; screen++) {
		scope_dl_round(&dl, screen ? 0.0f : SCOPE_TUBE_R);
		scope_dl_gain(&dl, screen ? SCOPE_FIT_GAIN : 1.0f, screen ? SCOPE_FIT_GAIN : 1.0f);
		scope_dl_box(&dl, screen ? SCOPE_SCREEN_X : 0.0f, screen ? SCOPE_SCREEN_Y : 0.0f);
		for (int i = 0; i < 240; i++) {
			const int a = i % CRAZY_ACTS;
			now = (double)(scope_rand() % 86000u);
			crazy_reset();
			for (int k = 0; k < 100; k++) frame(none);
			crazy_act(a);
			int n = 0;
			while (crazy_now() == a && n < 1500) { frame(none); n++; }
			if (n >= 1500) { printf("crazy: %s doesn't end\n", names[a]); bad++; }
			/* what it left: right again before the next can come (3 s), the numerals a little later */
			for (int k = 0; k < 145; k++) frame(none);
			if (fabsf(crazy_off(0)) > 0.16f || fabsf(crazy_off(1)) > 0.12f || fabsf(crazy_off(2)) > 0.16f) { printf("crazy: after %s the hands are %.2f %.2f %.2f off\n", names[a], (double)crazy_off(0), (double)crazy_off(1), (double)crazy_off(2)); bad++; }
			for (int k = 0; k < 300 && crazy_away() && crazy_now() < 0; k++) frame(none);
			if (crazy_away() && crazy_now() < 0) { printf("crazy: after %s %d numerals are missing\n", names[a], crazy_away()); bad++; }
		}
	}
	/* a day's worth of it at random, somebody at the buttons */
	crazy_reset();
	int acts = 0, last = -1, all = 0, right = 0;
	for (int i = 0; i < 50 * 3600; i++) {
		const uint32_t r = scope_rand() % 3000;
		frame((struct scope_input){.left = r == 0, .right = r == 1, .fire = r == 2 || r == 3});
		if (crazy_now() != last && (last = crazy_now()) >= 0) { acts++; all |= 1 << last; }
		right += fabsf(crazy_off(1)) < 0.05f && fabsf(crazy_off(0)) < 0.05f;
	}
	if (all != (1 << CRAZY_ACTS) - 1) { printf("crazy: acts never seen: %x\n", all); bad++; }
	crazy_sounds(false);
	if (scope_sfx_take() >= 0) { printf("crazy: a sound although they are off\n"); bad++; }
	if (!bad) printf("crazy: ok (%d acts in an hour, the time readable %.1f %% of it, at most %d orbits)\n", acts, 100.0 * right / (50 * 3600), most);
	return bad != 0;
}
