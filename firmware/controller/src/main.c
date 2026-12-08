/*
 * Arcade Scope Clock, controller (Pico 2 W). For now: the output to the
 * circle generator with the test pattern and the clock faces, a self-check
 * of the output, and commands over USB serial. No Wi-Fi, sound or pad yet.
 */
#include <stdio.h>

#include "beam.h"
#include "pico/stdlib.h"
#include "scope.h"
#include "selfcheck.h"

/* Octant 0 (the circle's leftmost point) starts three quarters into the
 * square waves: the 74LVC2G04 and the bandpass filter both invert, so X
 * follows +sin and Y +cos; leftmost is at 270 degrees. To be calibrated on
 * the scope once the circle generator runs. */
static const struct stream_cfg cfg = {
	.blank_phase = STREAM_STEPS * 3 / 4,
	.settle = 4,   /* 2 us dark after the DACs or the mux changed */
};

enum scene { SCENE_TEST, SCENE_DIGITAL, SCENE_ANALOG };
static const char *const scene_names[] = {"test pattern", "digital clock", "analog clock"};

static void help(void)
{
	printf("\nArcade Scope Clock controller\n"
	       "  t  test pattern   d  digital clock   a  analog clock\n"
	       "  k  self-check of the output (records GP2..GP19)\n"
	       "  s  statistics     ?  this help\n");
}

/* No time source yet: 12:00:00 at power-on */
static void fake_time(struct scope_time *t)
{
	uint64_t us = time_us_64();
	uint32_t sec = (uint32_t)(us / 1000000) + 12 * 3600;

	*t = (struct scope_time){2026, 12, 24, 4, (int)(sec / 3600 % 24), (int)(sec / 60 % 60), (int)(sec % 60),
	                         (float)(us % 1000000) / 1e6f, true};
}

int main(void)
{
	enum scene scene = SCENE_TEST;
	uint32_t stat_t = 0;
	int last_n = 0, last_orbits = 0;

	stdio_init_all();
	beam_start(&cfg);

	absolute_time_t next = get_absolute_time();
	for (;;) {
		int c = getchar_timeout_us(0);
		switch (c) {
		case 't': scene = SCENE_TEST; break;
		case 'd': scene = SCENE_DIGITAL; break;
		case 'a': scene = SCENE_ANALOG; break;
		case 'k': selfcheck_run(&cfg); break;
		case 's': stat_t = 0; break;
		case '?': case 'h': help(); break;
		default: break;
		}
		if (c == 't' || c == 'd' || c == 'a') printf("scene: %s\n", scene_names[scene]);

		struct scope_dl *dl = beam_frame_begin();
		struct scope_time t;
		scope_dl_begin(dl, 0, 0);
		fake_time(&t);
		if (scene == SCENE_TEST) scope_scene_test(dl);
		else if (scene == SCENE_DIGITAL) scope_scene_digital(dl, &t, false);
		else scope_scene_analog(dl, &t);
		last_n = dl->n;
		last_orbits = scope_dl_orbits(dl);
		beam_frame_publish(dl);

		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (now - stat_t >= 10000 || stat_t == 0) {
			struct beam_stats st;
			beam_get_stats(&st, 1);
			printf("%s: %d shapes, %d orbits per list; %lu lists, %lu blocks, slowest refill %lu us, %lu late\n",
			       scene_names[scene], last_n, last_orbits, (unsigned long)st.frames, (unsigned long)st.chunks,
			       (unsigned long)st.fill_us, (unsigned long)st.late);
			stat_t = now ? now : 1;
		}

		next = delayed_by_ms(next, 20);
		sleep_until(next);
	}
}
