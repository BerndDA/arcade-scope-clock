/*
 * Arcade Scope Clock, controller (Pico 2 W). The output to the circle
 * generator (core 1), the time over Wi-Fi (NTP), the gamepad over BLE, the
 * test pattern and the clock faces, a self-check of the output, the status
 * LED, commands over USB serial. No sound or games yet.
 */
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "led.h"
#include "pad.h"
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

enum scene { SCENE_TEST, SCENE_DIGITAL, SCENE_ANALOG };
static const char *const scene_names[] = {"test pattern", "digital clock", "analog clock"};
static enum scene scene = SCENE_DIGITAL;
static bool stat_now = true;

static void help(void)
{
	printf("\nArcade Scope Clock controller\n"
	       "  t  test pattern   d  digital clock   a  analog clock\n"
	       "  k  self-check of the output (records GP2..GP19)\n"
	       "  s  statistics     b  show the pad's reports     ?  this help\n"
	       "  Pad: Start = next scene\n"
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
	bool crlf = after_cr && c == '\n';   /* the \n of a \r\n: the line already ended */

	after_cr = c == '\r';
	if (crlf) return;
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
	case 't': scene = SCENE_TEST; printf("scene: %s\n", scene_names[scene]); break;
	case 'd': scene = SCENE_DIGITAL; printf("scene: %s\n", scene_names[scene]); break;
	case 'a': scene = SCENE_ANALOG; printf("scene: %s\n", scene_names[scene]); break;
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

	stdio_init_all();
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

		/* The pad: Start for the next scene */
		static uint8_t pad_prev;
		struct pad_state pad = pad_get();
		uint8_t pressed = pad.buttons & (uint8_t)~pad_prev;
		pad_prev = pad.buttons;
		if (pressed & PAD_START) {
			scene = (enum scene)((scene + 1) % 3);
			printf("scene: %s\n", scene_names[scene]);
		}

		struct scope_dl *dl = beam_frame_begin();
		struct scope_time t;
		scope_dl_begin(dl, 0, 0);
		clock_now(&t);
		if (wifi) led_poll(t.set, settings.ssid[0] != 0, pad.connected, pressed != 0);
		if (scene == SCENE_TEST) scope_scene_test(dl);
		else if (scene == SCENE_DIGITAL) scope_scene_digital(dl, &t, false);
		else scope_scene_analog(dl, &t);
		last_n = dl->n;
		last_orbits = scope_dl_orbits(dl);
		beam_frame_publish(dl);

		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (stat_now || now - stat_t >= 60000) {
			struct beam_stats st;
			beam_get_stats(&st, 1);
			printf("%s: %d shapes, %d orbits per list; %lu lists, %lu blocks, slowest refill %lu us, %lu late\n",
			       scene_names[scene], last_n, last_orbits, (unsigned long)st.frames, (unsigned long)st.chunks,
			       (unsigned long)st.fill_us, (unsigned long)st.late);
			stat_t = now;
			stat_now = false;
		}

		next = delayed_by_ms(next, 20);
		sleep_until(next);
	}
}
