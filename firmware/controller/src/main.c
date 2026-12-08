/*
 * Arcade Scope Clock, controller (Pico 2 W). The output to the circle
 * generator (core 1), the time over Wi-Fi (NTP), the gamepad over BLE, the
 * test pattern, the clock faces and the three games, a self-check of the
 * output, the status LED, commands over USB serial. No sound yet.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "game.h"
#include "led.h"
#include "pad.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "scope.h"
#include "selfcheck.h"
#include "settings.h"
#include "timesync.h"

/* Octant 0 (the circle's leftmost point) starts three quarters into the
 * square waves: the 74LVC2G04 and the bandpass filter both invert, so X
 * follows +sin and Y +cos; leftmost is at 270 degrees. To be calibrated on
 * the scope once the circle generator runs. */
static const struct stream_cfg cfg = {
	.blank_phase = STREAM_STEPS * 3 / 4,
	.settle = 4,   /* 2 us dark after the DACs or the mux changed */
};

enum scene { SCENE_TEST, SCENE_DIGITAL, SCENE_ANALOG, SCENE_CORE_GUARD, SCENE_RUNNER, SCENE_RING_DIVER, SCENE_COUNT };
static const char *const scene_names[] = {"test pattern", "digital clock", "analog clock",
                                          "CORE GUARD", "BEAM RUNNER", "RING DIVER"};
static enum scene scene = SCENE_DIGITAL;

/* A new scene; a game starts in attract mode (it plays itself until fire) */
static void set_scene(enum scene s)
{
	scene = s;
	if (s == SCENE_CORE_GUARD) core_guard_reset(true);
	else if (s == SCENE_RUNNER) runner_reset(true);
	else if (s == SCENE_RING_DIVER) ring_diver_reset(true);
	printf("scene: %s\n", scene_names[s]);
}

/* Start on the pad: the clock faces and the games in turn (the test pattern only by key) */
static void next_scene(void)
{
	set_scene(scene == SCENE_TEST || scene + 1 == SCENE_COUNT ? SCENE_DIGITAL : (enum scene)(scene + 1));
}

/* The next game; from the clock the first */
static void next_game(void)
{
	set_scene(scene < SCENE_CORE_GUARD || scene + 1 == SCENE_COUNT ? SCENE_CORE_GUARD : (enum scene)(scene + 1));
}

/* Burn-in drift: the whole picture wanders by up to 3 % of the half width
 * (about 1 mm on the tube), as in the simulator: 0.03 sin(t / 97 s) and
 * 0.03 sin(t / 131 s + 1). The phase from whole milliseconds modulo each
 * period, so it stays exact after weeks. Not for the test pattern, which is
 * for setting up. */
static bool drift_on = true;

static void drift(float *ox, float *oy)
{
	const float two_pi = 6.2831853f;
	uint64_t ms = time_us_64() / 1000;

	*ox = 0.03f * sinf((float)(ms % 609469u) * (two_pi / 609469.0f));          /* 2 pi 97 s */
	*oy = 0.03f * sinf((float)(ms % 823097u) * (two_pi / 823097.0f) + 1.0f);   /* 2 pi 131 s */
}

/* Game input from the serial keys: a terminal sends no key-up, so each key
 * holds for a moment (auto-repeat keeps it held) */
#define KEY_HOLD_MS 150
static uint32_t hold_left, hold_right, hold_fire;

static uint32_t ms_now(void) { return to_ms_since_boot(get_absolute_time()); }
static bool held(uint32_t until) { return (int32_t)(until - ms_now()) > 0; }
static bool stat_now = true;

static void help(void)
{
	printf("\nArcade Scope Clock controller\n"
	       "  t  test pattern   d  digital clock   a  analog clock\n"
	       "  k  self-check of the output (records GP2..GP19)\n"
	       "  s  statistics     b  show the pad's reports     ?  this help\n"
	       "  r  burn-in drift on/off (on at start)\n"
	       "  g  next game      arrows left/right, space: play (up arrow: fire)\n"
	       "  Pad: Start = next clock face or game; left/right, A, B or up: play\n"
	       "  @  the clock, then enter: @ alone shows it, @18:30[:15] or @2026-12-24 [18:30] sets it\n"
	       "     @wifi  store a Wi-Fi network (the time comes from NTP, every hour)\n"
	       "     @sync  connect again now     @tz [POSIX TZ]  show or set the time zone\n"
	       "     @forgetpad  forget the paired pad and search again\n");
}

static int days_in_month(int m, int y)
{
	static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

	return m == 2 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) ? 29 : d[m - 1];
}

/* Copy, cut to the destination's size */
static void copy(char *dst, size_t size, const char *src)
{
	size_t n = strlen(src);

	if (n >= size) n = size - 1;
	memcpy(dst, src, n);
	dst[n] = 0;
}

/* ---- Serial line input after @: a command, or the answer to a question */
enum line_kind { LINE_CMD, LINE_SSID, LINE_PASS };
static enum line_kind line_kind = LINE_CMD;
static int line_len = -1;   /* -1: not typing a line */
static char pending_ssid[sizeof settings.ssid];

static void ask(enum line_kind k, const char *prompt)
{
	printf("%s", prompt);
	line_kind = k;
	line_len = 0;
}

static void clock_command(const char *s)
{
	if (!strcmp(s, "wifi")) { ask(LINE_SSID, "Wi-Fi network (SSID; empty forgets it): "); return; }
	if (!strcmp(s, "forgetpad")) { pad_forget(); return; }
	if (!strcmp(s, "sync")) {
		if (!settings.ssid[0]) printf("no Wi-Fi network stored: @wifi\n");
		else timesync_connect();
		return;
	}
	if (!strncmp(s, "tz", 2) && (!s[2] || s[2] == ' ')) {
		const char *z = s[2] ? s + 3 : "";
		if (*z) {
			copy(settings.tz, sizeof settings.tz, z);
			clock_set_tz(settings.tz);
			settings_save();
		}
		printf("time zone %s (Germany: %s)\n", settings.tz, TZ_DEFAULT);
		clock_print();
		return;
	}

	struct scope_time t;
	int y, mo, d, h, mi, sec = 0, n;
	clock_now(&t);
	if (!t.set) { t.year = 2026; t.month = 1; t.day = 1; }
	if (strchr(s, '-')) {
		n = sscanf(s, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &sec);
		if (n < 3 || n == 4 || y < 2000 || y > 2099 || mo < 1 || mo > 12 || d < 1 || d > days_in_month(mo, y)) {
			printf("? @2026-12-24 18:30\n");
			return;
		}
		if (n == 3) { h = t.hour; mi = t.min; sec = t.sec; }
	} else if (*s) {
		n = sscanf(s, "%d:%d:%d", &h, &mi, &sec);
		if (n < 2) { printf("? @18:30 or @18:30:15\n"); return; }
		y = t.year; mo = t.month; d = t.day;
	} else {
		clock_print();
		return;
	}
	if (h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 59) {
		printf("? hours 0-23, minutes and seconds 0-59\n");
		return;
	}
	clock_set_local(y, mo, d, h, mi, sec);
	clock_print();
}

static void line_answer(enum line_kind k, const char *s)
{
	if (k == LINE_SSID) {
		if (!*s) {
			settings.ssid[0] = settings.pass[0] = 0;
			settings_save();
			timesync_connect();   /* disconnects */
			printf("Wi-Fi network forgotten\n");
			return;
		}
		copy(pending_ssid, sizeof pending_ssid, s);
		ask(LINE_PASS, "password (empty for an open network): ");
		return;
	}
	copy(settings.ssid, sizeof settings.ssid, pending_ssid);
	copy(settings.pass, sizeof settings.pass, s);
	settings_save();
	printf("stored\n");
	timesync_connect();
}

static void key(int c)
{
	static char line[80];
	static bool after_cr;
	static int esc;   /* arrow keys: ESC [ A..D */
	bool crlf = after_cr && c == '\n';   /* the \n of a \r\n: the line already ended */

	after_cr = c == '\r';
	if (crlf) return;
	if (esc == 1) { esc = c == '[' ? 2 : 0; return; }
	if (esc == 2) {
		esc = 0;
		uint32_t until = ms_now() + KEY_HOLD_MS;
		if (c == 'D') hold_left = until;
		else if (c == 'C') hold_right = until;
		else if (c == 'A') hold_fire = until;
		return;
	}
	if (c == 27 && line_len < 0) { esc = 1; return; }
	if (line_len >= 0) {   /* a line after @: echoed (the password as *), ends with enter */
		if (c == '\r' || c == '\n') {
			printf("\n");
			line[line_len] = 0;
			line_len = -1;
			enum line_kind k = line_kind;
			line_kind = LINE_CMD;
			if (k == LINE_CMD) clock_command(line);
			else line_answer(k, line);
		} else if ((c == 8 || c == 127) && line_len > 0) {
			line_len--;
			printf("\b \b");
		} else if (c >= ' ' && line_len < (int)sizeof line - 1) {
			line[line_len++] = (char)c;
			putchar(line_kind == LINE_PASS ? '*' : c);
		}
		return;
	}
	switch (c) {
	case '@': line_len = 0; line_kind = LINE_CMD; putchar('@'); break;
	case 't': set_scene(SCENE_TEST); break;
	case 'd': set_scene(SCENE_DIGITAL); break;
	case 'a': set_scene(SCENE_ANALOG); break;
	case 'g': next_game(); break;
	case 'r': drift_on = !drift_on; printf("drift %s\n", drift_on ? "on" : "off"); break;
	case ' ': hold_fire = ms_now() + KEY_HOLD_MS; break;
	case 'k': selfcheck_run(&cfg); break;
	case 's': stat_now = true; break;
	case 'b': {
		static bool on;
		on = !on;
		pad_set_log(on);
		printf("pad reports %s\n", on ? "shown" : "hidden");
		break;
	}
	case '?': case 'h': help(); break;
	default: break;
	}
}

int main(void)
{
	uint32_t stat_t = 0;
	int last_n = 0, last_orbits = 0;
	float last_ox = 0, last_oy = 0;

	stdio_init_all();
	scope_srand(get_rand_32());
	bool stored = settings_load();
	clock_set_tz(settings.tz);
	beam_start(&cfg);   /* first: it claims its PIO state machines and DMA channels */
	bool wifi = timesync_init();
	sleep_ms(1500);     /* time for a serial monitor to attach after the USB reset */
	help();
	printf("settings %s; time zone %s\n", stored ? "from the flash" : "default (none stored)", settings.tz);
	if (wifi) {
		if (settings.ssid[0]) timesync_connect();
		else printf("no Wi-Fi network stored: @wifi\n");
		pad_init();
	}

	absolute_time_t next = get_absolute_time();
	for (;;) {
		int c;
		while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) key(c);
		timesync_poll();
		pad_poll();

		/* The pad: Start for the next scene; the d-pad and A, B to play */
		static uint8_t pad_prev;
		struct pad_state pad = pad_get();
		uint8_t pressed = pad.buttons & (uint8_t)~pad_prev;
		pad_prev = pad.buttons;
		if (pressed & PAD_START) next_scene();
		struct scope_input in = {
			pad.left || held(hold_left),
			pad.right || held(hold_right),
			pad.up || (pad.buttons & (PAD_A | PAD_B)) || held(hold_fire),
		};
		const float dt = 0.02f;   /* the loop runs at a steady 50 Hz */
		if (scene == SCENE_CORE_GUARD) core_guard_update(dt, in);
		else if (scene == SCENE_RUNNER) runner_update(dt, in);
		else if (scene == SCENE_RING_DIVER) ring_diver_update(dt, in);
		while (scope_sfx_take() >= 0) {}   /* no sound yet */

		struct scope_dl *dl = beam_frame_begin();
		struct scope_time t;
		float ox = 0, oy = 0;
		if (drift_on && scene != SCENE_TEST) drift(&ox, &oy);
		scope_dl_begin(dl, ox, oy);
		last_ox = ox;
		last_oy = oy;
		clock_now(&t);
		if (wifi) led_poll(t.set, settings.ssid[0] != 0, pad.connected, pressed != 0);
		if (scene == SCENE_TEST) scope_scene_test(dl);
		else if (scene == SCENE_DIGITAL) scope_scene_digital(dl, &t, false);
		else if (scene == SCENE_ANALOG) scope_scene_analog(dl, &t);
		else if (scene == SCENE_CORE_GUARD) core_guard_draw(dl);
		else if (scene == SCENE_RUNNER) runner_draw(dl);
		else ring_diver_draw(dl);
		last_n = dl->n;
		last_orbits = scope_dl_orbits(dl);
		beam_frame_publish(dl);

		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (stat_now || now - stat_t >= 60000) {
			struct beam_stats st;
			beam_get_stats(&st, 1);
			printf("%s: %d shapes, %d orbits per list; %lu lists, %lu blocks, slowest refill %lu us, %lu late; drift %+d %+d per mille\n",
			       scene_names[scene], last_n, last_orbits, (unsigned long)st.frames, (unsigned long)st.chunks,
			       (unsigned long)st.fill_us, (unsigned long)st.late, (int)lroundf(last_ox * 1000), (int)lroundf(last_oy * 1000));
			stat_t = now;
			stat_now = false;
		}

		next = delayed_by_ms(next, 20);
		sleep_until(next);
	}
}
