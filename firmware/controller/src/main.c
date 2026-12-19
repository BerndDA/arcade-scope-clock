/*
 * Arcade Scope Clock, controller (Pico 2 W). The output to the circle
 * generator (core 1), the time over Wi-Fi (NTP), the gamepad over BLE, the
 * test pattern, the clock faces, the three games, SID TUNES, the menu, a self-check
 * of the output, the status LED, the clock's sounds (effects, BEAM RUNNER's
 * theme, chimes) for the SID board, video from the Mac over Wi-Fi, commands over USB serial, the Mac viewer
 * (picture and sound to simulator/pico.html).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "calib.h"
#include "letters.h"
#include "comics.h"
#include "hardware/flash.h"
#include "hardware/watchdog.h"
#include "game.h"
#include "bubble.h"
#include "giana.h"
#include "led.h"
#include "menu.h"
#include "pad.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "scope.h"
#include "selfcheck.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "timesync.h"
#include "tunes.h"
#include "vice.h"
#include "video.h"
#include "viewer.h"
#include "digi_play.h"
#include "sidtest.h"
#include "radio.h"

/* Octant 0 (the circle's leftmost point) starts three quarters into the
 * square waves: the 74LVC2G04 and the bandpass filter both invert, so X
 * follows +sin and Y +cos; leftmost is at 270 degrees. The phase and the
 * circles' Y/X come from the settings (@cal, calib.c). */
static struct stream_cfg cfg = {
	.blank_phase = STREAM_STEPS * 3 / 4,
	.settle = 4,   /* 2 us dark after the DACs or the mux changed */
};
static bool cal;   /* @cal: the calibration picture instead of the test pattern */
static bool letters;   /* @letters: the letters' brightness test instead */

static enum scene scene = SCENE_DIGITAL;
static enum scene before_video = SCENE_DIGITAL;   /* back there when the stream ends */
static enum scene before_trailer = SCENE_DIGITAL; /* and there when the trailer is over */

static uint32_t ms_now(void) { return to_ms_since_boot(get_absolute_time()); }

/* Settings are saved a while after the last change, so stepping through the
 * scenes doesn't write the flash (and darken the beam) each time */
#define SAVE_DELAY_MS 5000
#define WATCHDOG_MS 4000     /* the main loop runs every 20 ms; the slowest step (a settings save) takes 50 ms */
static bool save_pending;
static uint32_t save_at;

static void save_later(void)
{
	save_pending = true;
	save_at = ms_now() + SAVE_DELAY_MS;
}

/* The pad's screen: what the scene is and how to play it (pad.h). SID TUNES
 * and WEB RADIO send their own, with the tune or the station. */
static void scene_card(enum scene s, bool attract)
{
	static const char *const wday[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
	static const char *const month[] = {"January", "February", "March", "April", "May", "June", "July",
	                                    "August", "September", "October", "November", "December"};
	const char *nav = "START: next scene   MENU or SELECT: the menu";

	if (s == SCENE_TUNES || s == SCENE_RADIO) return;   /* their picture a second in, when it plays */
	if (s == SCENE_DIGITAL || s == SCENE_ANALOG || s == SCENE_TRAILER) pad_picture_none();   /* the time would stand still */
	else pad_picture_later(0);   /* this frame's */
	pad_card_begin();
	switch (s) {
	case SCENE_TEST:
		pad_card_line('K', "SETUP");
		pad_card_line('T', "Test pattern");
		pad_card_line('X', "For setting up the scope or the tube: size, centre, focus and the circle's phase.");
		break;
	case SCENE_DIGITAL:
	case SCENE_ANALOG: {
		struct scope_time t;
		clock_now(&t);
		pad_card_line('K', "CLOCK");
		pad_card_line('T', s == SCENE_DIGITAL ? "Digital clock" : "Analog clock");
		if (t.set) pad_card_line('S', "%s, %d %s %d", wday[t.wday % 7], t.day, month[(t.month + 11) % 12], t.year);
		else pad_card_line('S', "The time isn't known yet");
		pad_card_line('L', "Wi-Fi\t%s%s%s", settings.ssid[0] ? settings.ssid : "none (@wifi)", settings.ssid[0] ? ", " : "",
		              settings.ssid[0] ? timesync_state() : "");
		pad_card_line('L', "Hours\t%s", settings.h12 ? "12" : "24");
		break;
	}
	case SCENE_CORE_GUARD:
		pad_card_line('K', "GAME");
		pad_card_line('T', "CORE GUARD");
		pad_card_line('X', "A turret circles the core and shoots the rocks that fall in. Eight shield segments protect the core.");
		pad_card_line('H', "LEFT / RIGHT: circle the core   A or B: fire");
		break;
	case SCENE_RUNNER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "BEAM RUNNER");
		pad_card_line('X', "Run, jump, stomp the sparks, grab the rings and reach the spinning exit.");
		pad_card_line('H', "LEFT / RIGHT: run   A, B or UP: jump (hold it: higher)");
		break;
	case SCENE_RING_DIVER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "RING DIVER");
		pad_card_line('X', "A flight through a tunnel of rings: turn to the gap in each gate.");
		pad_card_line('H', "LEFT / RIGHT: turn in the tunnel");
		break;
	case SCENE_COMICS:
		pad_card_line('K', "COMICS");
		pad_card_line('T', "xkcd on the scope");
		if (comic_count()) pad_card_line('L', "Comics\t%d", comic_count());
		else pad_card_line('X', "No comics in the flash: make comics.");
		pad_card_line('S', "by Randall Munroe, xkcd.com (CC BY-NC 2.5)");
		pad_card_line('H', "LEFT / RIGHT: the comic   A: the next page");
		break;
	case SCENE_KIWI:
		pad_card_line('K', "ORACLE");
		pad_card_line('T', "KIWI DES SCHICKSALS");
		pad_card_line('X', "Ask the kiwi a question, then press A: it spins its seeds and answers.");
		pad_card_line('H', "A: ask the kiwi");
		break;
	case SCENE_GIANA:
		pad_card_line('K', "GAME");
		pad_card_line('T', "GIANA SISTERS");
		pad_card_line('X', giana_there() ? "The C64 game, on the clock's own C64. Giana runs, jumps and headbutts the blocks." : "No game in the flash: make giana.");
		pad_card_line('H', "LEFT / RIGHT: run   A or UP: jump   B: fire");
		break;
	case SCENE_BUBBLE:
		pad_card_line('K', "GAME");
		pad_card_line('T', "BUBBLE BOBBLE");
		pad_card_line('X', bubble_there() ? "Level 1 of the C64 game. You are Fizz, a tiny dragon: catch the Jellies in bubbles, then burst them." : "No game in the flash: make bubble.");
		pad_card_line('H', "LEFT / RIGHT: run   A or UP: jump   B: blow a bubble");
		break;
	case SCENE_TRAILER:
		pad_card_line('K', "CINEMA");
		pad_card_line('T', "TRAILER");
		pad_card_line('X', "ORBY SURROUND 1.0: one orbit, three voices, all around you. 44 seconds; turn the volume up.");
		pad_card_line('H', "A: from the start");
		break;
	case SCENE_VIDEO:
		pad_card_line('K', "VIDEO");
		pad_card_line('T', "TV from the Mac");
		pad_card_line('X', "make ard or make zdf on the Mac starts it. While it plays the pad is off; it comes back when the video ends.");
		break;
	default:
		break;
	}
	if (s >= SCENE_CORE_GUARD && s <= SCENE_RING_DIVER && attract) pad_card_line('H', "A: start (it plays itself until then)");
	pad_card_line('H', "%s", nav);
	pad_card_send();
}

/* Scenes that need the SID for themselves or the C64's RAM: not while VICE plays (vice.h) */
static bool needs_sid(enum scene s) { return s == SCENE_TRAILER || s == SCENE_TUNES || s == SCENE_RADIO || s == SCENE_VIDEO || s == SCENE_GIANA || s == SCENE_BUBBLE; }

/* A new scene; a game starts in attract mode (it plays itself until fire),
 * or at once when picked in the menu. The scene comes back after a restart
 * (not the test pattern, VIDEO or the trailer). */
static void set_scene(enum scene s, bool attract)
{
	if (vice_active() && needs_sid(s)) {
		printf("%s: not while VICE has the SID\n", scene_names[s]);
		return;
	}
	cal = false;
	letters = false;
	if (scene == SCENE_VIDEO) video_leave();   /* first: it gives back the memory of the lists and SID TUNES */
	else if (s == SCENE_VIDEO) before_video = scene;
	if (scene == SCENE_RADIO && s != SCENE_RADIO) radio_leave();
	if (scene == SCENE_GIANA) giana_leave();
	if (scene == SCENE_BUBBLE) bubble_leave();
	if (scene == SCENE_TRAILER) sound_stop();
	else if (s == SCENE_TRAILER) before_trailer = scene == SCENE_TEST || scene == SCENE_VIDEO ? SCENE_DIGITAL : scene;
	if (scene == SCENE_TUNES && s != SCENE_TUNES) {
		tunes_leave();
		sound_resume();
	}
	if ((s == SCENE_TUNES || s == SCENE_RADIO || s == SCENE_GIANA || s == SCENE_BUBBLE || s == SCENE_TRAILER) && s != scene) sidtest_stop();   /* they take the SID */
	if (s == SCENE_TUNES && scene != SCENE_TUNES) {
		digi_stop();   /* SID TUNES takes the SID */
		sound_pause();
		tunes_enter();
	}
	if (s == SCENE_RADIO && scene != SCENE_RADIO) radio_enter();
	if (s == SCENE_GIANA) {
		digi_stop();   /* also @radio: it has the C64's RAM */
		giana_enter(attract);
	}
	if (s == SCENE_BUBBLE) {
		digi_stop();
		bubble_enter(attract);
	}
	if (s == SCENE_TRAILER) {
		digi_stop();   /* @digi, @radio in another scene */
		trailer_reset();
	}
	scene = s;
	if (s == SCENE_CORE_GUARD) core_guard_reset(attract);
	else if (s == SCENE_RUNNER) runner_reset(attract);
	else if (s == SCENE_RING_DIVER) ring_diver_reset(attract);
	else if (s == SCENE_COMICS) comic_reset();
	else if (s == SCENE_KIWI) kiwi_reset(attract);
	else if (s == SCENE_VIDEO) video_enter();
	printf("scene: %s\n", scene_names[s]);
	scene_card(s, attract);
	if (s != SCENE_TEST && s != SCENE_VIDEO && s != SCENE_TRAILER && settings.scene != s) {
		settings.scene = (uint8_t)s;
		save_later();
	}
}

/* Start on the pad: the clock faces and the games in turn (the test pattern only by key) */
static void next_scene(void)
{
	enum scene s = scene;

	do s = s == SCENE_TEST || s + 1 == SCENE_COUNT ? SCENE_DIGITAL : (enum scene)(s + 1);
	while ((vice_active() && needs_sid(s)) || (s == SCENE_GIANA && !giana_there()) || (s == SCENE_BUBBLE && !bubble_there()));
	set_scene(s, true);
}

/* VICE takes the SID, and gives it back: the scene with it, if it had to go */
static enum scene before_vice = SCENE_COUNT;   /* SCENE_COUNT: it could stay */

static void vice_takes(void)
{
	before_vice = SCENE_COUNT;
	if (needs_sid(scene)) {
		before_vice = scene;
		set_scene(SCENE_DIGITAL, true);
	}
	sidtest_stop();
	digi_stop();   /* @digi, @radio in another scene */
	sound_pause();
	printf("VICE has the SID\n");
}

static void vice_gives(void)
{
	sound_resume();
	printf("VICE is gone\n");
	if (before_vice != SCENE_COUNT && scene == SCENE_DIGITAL) set_scene(before_vice, true);
}

/* The next game; from the clock the first */
static void next_game(void)
{
	set_scene(scene < SCENE_CORE_GUARD || scene + 1 == SCENE_COUNT ? SCENE_CORE_GUARD : (enum scene)(scene + 1), true);
}

/* Burn-in drift: the whole picture wanders by up to 3 % of the half width
 * (about 1 mm on the tube), as in the simulator: 0.03 sin(t / 97 s) and
 * 0.03 sin(t / 131 s + 1). The phase from whole milliseconds modulo each
 * period, so it stays exact after weeks. Not for the test pattern, which is
 * for setting up. On or off in the settings. */

static void drift(float *ox, float *oy)
{
	const float two_pi = 6.2831853f;
	uint64_t ms = time_us_64() / 1000;

	*ox = 0.03f * sinf((float)(ms % 609469u) * (two_pi / 609469.0f));          /* 2 pi 97 s */
	*oy = 0.03f * sinf((float)(ms % 823097u) * (two_pi / 823097.0f) + 1.0f);   /* 2 pi 131 s */
}

/* The Bluetooth rune while the pad is connected. Against burn-in it travels
 * round the edge, one lap an hour (6 degrees a minute: too slow to see it
 * move), anticlockwise from just left of 12 o'clock, where it starts after
 * a restart. On the tube at 1.17 of the 1.3 edge; on a scope (the 1.3 edge
 * falls past its ±1) along the square's border at 0.93. */
#define BLE_LAP_MS 3600000u

static void ble_mark(struct scope_dl *dl)
{
	float u = (float)(time_us_64() / 1000 % BLE_LAP_MS) / (float)BLE_LAP_MS;   /* 0..1 of the lap */

	if (settings.round) {
		float a = 1.8326f + u * 6.2831853f;   /* from 105 degrees */
		scope_ble_mark(dl, 1.17f * cosf(a), 1.17f * sinf(a), 0.1f);
		return;
	}
	scope_dl_gain(dl, 1.0f, 1.0f);   /* GIANA SISTERS and BUBBLE BOBBLE have their own, and a round edge */
	scope_dl_round(dl, 0.0f);
	/* The square: 4 sides, anticlockwise from the top, a little left of its middle */
	const float e = 0.93f;
	float p = fmodf(u * 4.0f + 0.66f, 4.0f), t = p - floorf(p);
	float x, y;
	switch ((int)p) {
	case 0: x = e - 2.0f * e * t; y = e; break;     /* top, right to left */
	case 1: x = -e; y = e - 2.0f * e * t; break;    /* left, down */
	case 2: x = -e + 2.0f * e * t; y = -e; break;   /* bottom, to the right */
	default: x = e; y = -e + 2.0f * e * t; break;   /* right, up */
	}
	scope_ble_mark(dl, x, y, 0.1f);
}

/* Game input from the serial keys: a terminal sends no key-up, so each key
 * holds for a moment (auto-repeat keeps it held) */
#define KEY_HOLD_MS 150
static uint32_t hold_left, hold_right, hold_fire;

static bool held(uint32_t until) { return (int32_t)(until - ms_now()) > 0; }
static bool stat_now = true;

/* ---- The menu (menu.c): opened with Menu or Select on the pad, or m */
#define MENU_IDLE_MS 30000   /* closes after 30 s without a key */
static bool menu_open, wait_release;
static uint32_t menu_t;

static void open_menu(void)
{
	menu_open = true;
	menu_reset();   /* opens on the first page */
	menu_t = ms_now();
	printf("menu\n");
}

/* The menu on the pad's screen as well, the chosen line marked (E: its value
 * can be changed): every frame
 * while it is open, but only a change goes out (pad.h) */
static void menu_card(void)
{
	struct scope_menu_line lines[MENU_LINES_MAX];
	const char *title;
	int sel, n = menu_lines(&title, lines, &sel);

	pad_card_begin();
	pad_card_line('K', "%s", title);
	for (int i = 0; i < n; i++) {
		const char *v = lines[i].value && *lines[i].value ? lines[i].value : "";
		pad_card_line(i != sel ? 'M' : lines[i].edit ? 'E' : 'N', "%s\t%s", lines[i].label, v);
	}
	pad_card_line('H', "UP / DOWN: choose   LEFT / RIGHT: change");
	pad_card_line('H', "A: select   B: back   MENU or SELECT: close");
	pad_overlay_send();
}

static void close_menu(void)
{
	menu_open = false;
	pad_overlay_end();   /* the scene's card again */
	wait_release = true;   /* the button that closed it shouldn't fire or start the game */
	if (save_pending && !vice_active()) {   /* the flash would hold VICE's notes up: saved after it */
		settings_save();
		save_pending = false;
	}
	printf("menu closed\n");
}

static void cal_enter(void);

static void menu_input(enum menu_key k)
{
	menu_t = ms_now();
	switch (menu_key(k)) {
	case MENU_CLOSE: close_menu(); break;
	case MENU_SCENE: set_scene(menu_scene(), false); close_menu(); break;
	case MENU_SETTING: save_later(); break;
	case MENU_CAL: cal_enter(); close_menu(); break;
	default: break;
	}
}

/* A held direction repeats in the menu: once on press, then after 400 ms every 120 ms */
struct repeat {
	bool was;
	uint32_t next;
};

static bool repeat(struct repeat *r, bool on, uint32_t now)
{
	bool fire = false;

	if (on && !r->was) { fire = true; r->next = now + 400; }
	else if (on && (int32_t)(now - r->next) >= 0) { fire = true; r->next = now + 120; }
	r->was = on;
	return fire;
}

#ifdef SID_KICK
#define DIGI_DAC " [dac|sid]"   /* the SIDKick's DAC mode (the default) or its SID */
#else
#define DIGI_DAC ""
#endif

static void help(void)
{
	printf("\nArcade Scope Clock controller\n"
	       "  t  test pattern   d  digital clock   a  analog clock\n"
	       "  k  self-check of the output (records GP2..GP19)\n"
	       "  s  statistics     b  show the pad's reports     ?  this help\n"
	       "  m  menu on the scope: arrows choose and change, enter picks, q or m closes\n"
	       "  r  burn-in drift on/off\n"
	       "  v  VIDEO: a picture from the Mac over Wi-Fi (make ard)\n"
	       "  g  next game      arrows left/right, space: play (up arrow: fire)\n"
	       "     SID TUNES: left/right the tune, fire the next song (make tunes loads them)\n"
	       "     COMICS: left/right the comic, fire the next page (make comics loads them)\n"
	       "     GIANA SISTERS: arrows left/right, space jumps (make giana loads it)\n"
	       "     BUBBLE BOBBLE: arrows left/right, space jumps and blows (make bubble loads it)\n"
	       "  Pad: Start = next clock face, game, SID TUNES or COMICS; left/right, A, B or up: play;\n"
	       "       Menu or Select: the menu (d-pad, A picks, B back)\n"
	       "  @  the clock, then enter: @ alone shows it, @18:30[:15] or @2026-12-24 [18:30] sets it\n"
	       "     @wifi  store a Wi-Fi network (the time comes from NTP, every hour)\n"
	       "     @sync  connect again now     @tz [POSIX TZ]  show or set the time zone\n"
	       "     @forgetpad  forget the paired pad and search again\n"
#ifdef WITH_CLIP
	       "     @digi [6581|8580] [16|22|32|44] [s0|s1|s2]" DIGI_DAC "  a sampled clip on the SID (again: stop)\n"
#endif
	       "     @radio  web radio on the SID: the stations and options; @radio N [options] plays one, @radio off\n"
	       "     @sidtest  voices, data bits and volume in turn, to find a bad bus line (again: stop)\n"
	       "     @cal  calibrate the circle generator: arrows up/down choose SIZE, Y/X, PHASE or SETTLE,\n"
	       "           left/right change it (stored); @cal again: the test pattern; @cal reset\n"
	       "     @letters  the letters' brightness: left/right THIN (short strokes on fewer passes), up/down the\n"
	       "           list's length (slower passes: flicker); @letters again: the test pattern\n");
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

/* ---- @cal or CALIBRATE in the menu: the circle generator's calibration (calib.c) */
static void cal_enter(void)
{
	set_scene(SCENE_TEST, true);
	cal = true;
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Calibrate");
	pad_card_line('X', "Up/down: SIZE, Y/X, PHASE or SETTLE; left/right change it. SIZE: the square's corners meet. "
	                   "Y/X: the circle touches the square. PHASE: the arcs from tick to tick. SETTLE: the small circles' "
	                   "gap. RV1, RV2: thin diagonals. START leaves.");
	pad_card_send();
	calib_print();
}

/* An arrow ('A' up .. 'D' left), from the console or the pad's d-pad */
static void cal_arrow(int c)
{
	if (!calib_arrow(c)) return;
	calib_cfg(&cfg);
	beam_set_cfg(&cfg);
	save_later();
}

/* ---- @letters: the letters' brightness, short strokes on fewer passes (letters.c) */
static void letters_enter(void)
{
	set_scene(SCENE_TEST, true);
	letters = true;
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Letters");
	pad_card_line('X', "Left: as before. Right: short strokes on fewer passes of the list. Left/right: THIN off, 2, 3, 4, 6, 8. "
	                   "Up/down: the list padded with dark orbits, so the passes come slower (flicker). START leaves.");
	pad_card_send();
	letters_print();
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
	if (!strcmp(s, "sidtest")) {
		if (scene == SCENE_TUNES || scene == SCENE_RADIO || scene == SCENE_GIANA || scene == SCENE_BUBBLE || scene == SCENE_TRAILER) printf("sidtest: not in SID TUNES, WEB RADIO, GIANA SISTERS, BUBBLE BOBBLE or TRAILER (they have the SID)\n");
		else sidtest_command();
		return;
	}
	if (!strncmp(s, "digi", 4) && (!s[4] || s[4] == ' ')) {
		sidtest_stop();
		if (scene == SCENE_TUNES || scene == SCENE_GIANA || scene == SCENE_BUBBLE || scene == SCENE_TRAILER) printf("digi: not in SID TUNES, GIANA SISTERS, BUBBLE BOBBLE or TRAILER (they have the SID)\n");
		else digi_command(s[4] ? s + 5 : "");
		return;
	}
	if (!strncmp(s, "radio", 5) && (!s[5] || s[5] == ' ')) {
		sidtest_stop();
		if (scene == SCENE_TUNES || scene == SCENE_GIANA || scene == SCENE_BUBBLE || scene == SCENE_TRAILER) printf("radio: not in SID TUNES, GIANA SISTERS, BUBBLE BOBBLE or TRAILER (they have the SID)\n");
		else {
			uint8_t was = settings.station;
			radio_command(s + 5);
			if (settings.station != was) save_later();
		}
		return;
	}
	if (!strncmp(s, "cal", 3) && (!s[3] || s[3] == ' ')) {
		if (!strcmp(s + 3, " reset")) {
			settings.cal_yx = 0;
			settings.cal_phase = 0;
			settings.cal_settle = 0;
			settings.cal_size = 0;
			calib_cfg(&cfg);
			beam_set_cfg(&cfg);
			save_later();
			calib_print();
		} else if (s[3]) {
			printf("? @cal, @cal reset\n");
		} else if (cal) {
			set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		} else {
			cal_enter();
		}
		return;
	}
	if (!strcmp(s, "letters")) {
		if (letters) set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		else letters_enter();
		return;
	}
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
	if (crlf || viewer_key(c)) return;
	if (esc == 1) { esc = c == '[' ? 2 : 0; return; }
	if (esc == 2) {
		esc = 0;
		if (cal && !menu_open) {
			cal_arrow(c);
			return;
		}
		if (letters && !menu_open) {
			letters_arrow(c);
			return;
		}
		if (menu_open) {
			if (c == 'A') menu_input(MENU_UP);
			else if (c == 'B') menu_input(MENU_DOWN);
			else if (c == 'C') menu_input(MENU_RIGHT);
			else if (c == 'D') menu_input(MENU_LEFT);
			return;
		}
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
	if (menu_open) {
		switch (c) {
		case 'w': menu_input(MENU_UP); return;
		case 's': menu_input(MENU_DOWN); return;
		case 'a': menu_input(MENU_LEFT); return;
		case 'd': menu_input(MENU_RIGHT); return;
		case ' ': case '\r': case '\n': menu_input(MENU_OK); return;
		case 'm': case 'q': case 8: case 127: menu_input(MENU_BACK); return;
		default: break;   /* the other keys as usual */
		}
	}
	switch (c) {
	case 'm': open_menu(); break;
	case '@': line_len = 0; line_kind = LINE_CMD; putchar('@'); break;
	case 't': set_scene(SCENE_TEST, true); break;
	case 'd': set_scene(SCENE_DIGITAL, true); break;
	case 'a': set_scene(SCENE_ANALOG, true); break;
	case 'g': next_game(); break;
	case 'v': set_scene(SCENE_VIDEO, true); break;
	case 'r':
		settings.drift = !settings.drift;
		printf("drift %s\n", settings.drift ? "on" : "off");
		save_later();
		break;
	case ' ': hold_fire = ms_now() + KEY_HOLD_MS; break;
	case 'k':
		if (video_playing()) printf("selfcheck: not while a video plays\n");
		else selfcheck_run(&cfg);
		break;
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

/* A list to draw into: the drift, and the tube's edge and size */
static int last_n, last_orbits;   /* for the statistics */
static float last_ox, last_oy;

static struct scope_dl *list_begin(void)
{
	struct scope_dl *dl = beam_frame_begin();
	float ox = 0, oy = 0;

	if (settings.drift && (scene != SCENE_TEST || menu_open)) drift(&ox, &oy);
	scope_dl_begin(dl, ox, oy);
	scope_dl_round(dl, settings.round ? SCOPE_TUBE_R : 0.0f);   /* the tube cuts the picture round */
	if (settings.round) scope_dl_gain(dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);   /* and sizes it (the DG7-74A) */
	else scope_dl_gain(dl, 1.0f, 1.0f);   /* a scope: as drawn */
	last_ox = ox;
	last_oy = oy;
	return dl;
}

/* To the output and the viewer */
static void list_end(struct scope_dl *dl)
{
	if (!(scene == SCENE_TEST && letters && !menu_open)) scope_dl_thin_limit(dl, SCOPE_THIN_MAX_ORBITS);   /* @letters: unlimited, to see the flicker */
	last_n = dl->n;
	last_orbits = scope_dl_orbits(dl);
	beam_frame_publish(dl);
	viewer_frame(dl, ((scene == SCENE_TUNES || scene == SCENE_RADIO) && !menu_open ? VIEWER_TUNES : 0) |
	                 VIEWER_SCREEN | (settings.round ? VIEWER_ROUND : 0) |
#ifdef SCOPE_TUBE_DG7_74A
	                 VIEWER_DG7_74A
#else
	                 0
#endif
	);
}

int main(void)
{
	uint32_t stat_t = 0;

	stdio_init_all();
	scope_srand(get_rand_32());
	bool stored = settings_load();
	clock_set_tz(settings.tz);
	calib_cfg(&cfg);
	beam_start(&cfg);   /* first: it claims its PIO state machines and DMA channels */
	sid_bus_init();
	sound_init();
	comic_pack((const uint8_t *)(XIP_BASE + COMICS_OFFSET), COMICS_SIZE);   /* make comics; none: erased flash */
	bool wifi = timesync_init();
	sleep_ms(1500);     /* time for a serial monitor to attach after the USB reset */
	help();
	printf("settings %s; time zone %s, 12 hours %s, drift %s, screen %s\n", stored ? "from the flash" : "default (none stored)",
	       settings.tz, settings.h12 ? "on" : "off", settings.drift ? "on" : "off", settings.round ? "tube (round)" : "scope");
	if (wifi) {
		if (settings.ssid[0]) timesync_connect();
		else printf("no Wi-Fi network stored: @wifi\n");
		pad_init();
		video_init();
	}
	vice_init(vice_takes, vice_gives);
	set_scene(settings.scene > SCENE_TEST && settings.scene < SCENE_COUNT ? (enum scene)settings.scene : SCENE_DIGITAL, true);
	/* A hung core 0 (Wi-Fi, BTstack, the flash) would leave the last picture
	 * standing: a wrong time, and no burn-in drift. The main loop feeds the
	 * watchdog every 20 ms; after 4 s without it the Pico starts again.
	 * Paused while a debugger holds the cores. */
	if (watchdog_caused_reboot()) printf("started again by the watchdog: the main loop had stopped\n");
	watchdog_enable(WATCHDOG_MS, true);

	absolute_time_t next = get_absolute_time();
	for (;;) {
		int c;
		while (!vice_active() && (c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT)
			if (!vice_byte(c)) key(c);
		vice_poll();
		timesync_poll();
		pad_poll();

		/* The pad: Menu or Select for the menu, Start for the next scene; the
		 * d-pad and A, B to play */
		static uint8_t pad_prev;
		static struct repeat rep_u, rep_d, rep_l, rep_r;
		uint32_t now = ms_now();
		struct pad_state pad = pad_get();
		uint8_t pressed = pad.buttons & (uint8_t)~pad_prev;
		pad_prev = pad.buttons;
		if (menu_open) {
			if (pressed & (PAD_MENU | PAD_SELECT)) close_menu();
			else if (pressed & PAD_A) menu_input(MENU_OK);
			else if (pressed & PAD_B) menu_input(MENU_BACK);
			if (repeat(&rep_u, pad.up, now)) menu_input(MENU_UP);
			if (repeat(&rep_d, pad.down, now)) menu_input(MENU_DOWN);
			if (repeat(&rep_l, pad.left, now)) menu_input(MENU_LEFT);
			if (repeat(&rep_r, pad.right, now)) menu_input(MENU_RIGHT);
			if (menu_open && now - menu_t > MENU_IDLE_MS) close_menu();
		} else {
			if (pressed & (PAD_MENU | PAD_SELECT)) open_menu();
			else if (pressed & PAD_START) next_scene();
			if (cal) {   /* the d-pad changes the calibration, held: repeats */
				if (repeat(&rep_u, pad.up, now)) cal_arrow('A');
				if (repeat(&rep_d, pad.down, now)) cal_arrow('B');
				if (repeat(&rep_r, pad.right, now)) cal_arrow('C');
				if (repeat(&rep_l, pad.left, now)) cal_arrow('D');
			}
			if (letters) {   /* the d-pad: thin and the list's length */
				if (repeat(&rep_u, pad.up, now)) letters_arrow('A');
				if (repeat(&rep_d, pad.down, now)) letters_arrow('B');
				if (repeat(&rep_r, pad.right, now)) letters_arrow('C');
				if (repeat(&rep_l, pad.left, now)) letters_arrow('D');
			}
		}
		struct scope_input in = {
			pad.left || held(hold_left),
			pad.right || held(hold_right),
			pad.up || (pad.buttons & (PAD_A | PAD_B)) || held(hold_fire),
		};
		if (wait_release) {
			if (in.left || in.right || in.fire) in = (struct scope_input){0};
			else wait_release = false;
		}
		const float dt = 0.02f;   /* the loop runs at a steady 50 Hz */
		if (!menu_open) {   /* the game waits behind the menu */
			if (scene == SCENE_CORE_GUARD) core_guard_update(dt, in);
			else if (scene == SCENE_RUNNER) runner_update(dt, in);
			else if (scene == SCENE_RING_DIVER) ring_diver_update(dt, in);
			else if (scene == SCENE_COMICS) comic_update(dt, in);
			else if (scene == SCENE_KIWI) kiwi_update(dt, in);
		}
		if (scene == SCENE_GIANA) giana_update(menu_open, in, wait_release ? (struct pad_state){0} : pad);
		if (scene == SCENE_BUBBLE) bubble_update(menu_open, in, wait_release ? (struct pad_state){0} : pad);
		/* A tune plays on behind the menu */
		if (scene == SCENE_TUNES) tunes_update(menu_open ? (struct scope_input){0} : in);
		if (scene == SCENE_RADIO && radio_update(menu_open ? (struct scope_input){0} : in)) save_later();
		if (scene == SCENE_TRAILER) {   /* runs on behind the menu, with its sound */
			trailer_update(dt, menu_open ? (struct scope_input){0} : in);
			if (trailer_done() && !menu_open) set_scene(before_trailer, true);   /* and now the main feature */
		}
		if (scene == SCENE_VIDEO && video_update(!menu_open)) set_scene(before_video, true);
		if (!menu_open && video_called() && scene != SCENE_VIDEO) {   /* the Mac or VICE sends a picture */
			printf("video: asked for by the Mac\n");
			set_scene(SCENE_VIDEO, true);
		}
		radio_poll();
		digi_update();
		sidtest_update();
		if (save_pending && !menu_open && !vice_active() && (int32_t)(now - save_at) >= 0) {
			settings_save();
			save_pending = false;
		}

		struct scope_time t;
		clock_now(&t);
		sound_frame(scene == SCENE_RUNNER, scene == SCENE_TRAILER && trailer_playing(), &t);   /* the effects of this frame's update start now */
		if (wifi && !video_playing()) led_poll(t.set, settings.ssid[0] != 0, pad.connected, pressed != 0);
		if (!video_playing()) {   /* a video draws itself, and has the lists' memory */
			struct scope_dl *dl = list_begin();
			if (menu_open) {
				menu_draw(dl);
				menu_card();
			}
			else if (scene == SCENE_TEST && cal) calib_draw(dl);
			else if (scene == SCENE_TEST && letters) letters_draw(dl);
			else if (scene == SCENE_TEST) scope_scene_test(dl);
			else if (scene == SCENE_DIGITAL) scope_scene_digital(dl, &t, settings.h12);
			else if (scene == SCENE_ANALOG) scope_scene_analog(dl, &t);
			else if (scene == SCENE_CORE_GUARD) core_guard_draw(dl);
			else if (scene == SCENE_RUNNER) runner_draw(dl);
			else if (scene == SCENE_RING_DIVER) ring_diver_draw(dl);
			else if (scene == SCENE_RADIO) radio_draw(dl, dt);
			else if (scene == SCENE_COMICS) comic_draw(dl);
			else if (scene == SCENE_KIWI) kiwi_draw(dl);
			else if (scene == SCENE_VIDEO) video_draw(dl);
			else if (scene == SCENE_GIANA) giana_draw(dl);
			else if (scene == SCENE_BUBBLE) bubble_draw(dl);
			else if (scene == SCENE_TRAILER) trailer_draw(dl);
			else tunes_draw(dl, dt);
			if (!menu_open && pad_picture_due()) pad_picture_take(dl);   /* the pad's card */
			if (pad.connected && scene != SCENE_TEST) ble_mark(dl);   /* after the snapshot: not on the card */
			list_end(dl);
		}

		if (stat_now || now - stat_t >= 60000) {
			struct beam_stats st;
			beam_get_stats(&st, 1);
			printf("%s%s: %d shapes, %d orbits per list; %lu lists, %lu blocks, slowest refill %lu us, %lu late; drift %+d %+d per mille\n",
			       menu_open ? "menu over " : "", scene_names[scene], last_n, last_orbits, (unsigned long)st.frames, (unsigned long)st.chunks,
			       (unsigned long)st.fill_us, (unsigned long)st.late, (int)lroundf(last_ox * 1000), (int)lroundf(last_oy * 1000));
			if (scene == SCENE_TUNES) {
				struct sid_bus_stats sb;
				sid_bus_get_stats(&sb, true);
				printf("tunes: the emulator takes %d %% of core 0; SID bus: %lu writes, latest %lu us late, %lu waiting at most, %lu dropped\n",
				       tunes_load(), (unsigned long)sb.writes, (unsigned long)sb.late_max, (unsigned long)sb.queued_max,
				       (unsigned long)sb.dropped);
			}
			if (scene == SCENE_GIANA || scene == SCENE_BUBBLE) {
				struct sid_bus_stats sb;
				sid_bus_get_stats(&sb, true);
				printf("game: %s; SID bus: %lu writes, latest %lu us late, %lu dropped\n", scene == SCENE_GIANA ? giana_stats() : bubble_stats(), (unsigned long)sb.writes,
				       (unsigned long)sb.late_max, (unsigned long)sb.dropped);
			}
			if (video_playing()) printf("video: %s\n", video_stats());
			if (vice_active()) printf("SID: %s\n", vice_stats());
			if (viewer_on()) {
				uint32_t sk, lost;
				viewer_stats(&sk, &lost);
				printf("viewer: %lu frames skipped (the page fell behind), %lu SID writes lost\n", (unsigned long)sk,
				       (unsigned long)lost);
			}
			stat_t = now;
			stat_now = false;
		}

		watchdog_update();
		next = delayed_by_ms(next, 20);
		while (video_playing() && !time_reached(next)) {   /* its frames come at their own times */
			if (video_show()) {   /* shapes: an ordinary list */
				struct scope_dl *dl = list_begin();
				video_shapes_draw(dl);
				list_end(dl);
			}
			digi_update();   /* its sound (video.c) a few samples at a time: 20 ms in one go held up the frames */
			sleep_us(500);
		}
		while (vice_active() && !time_reached(next)) {   /* VICE's writes come all the time */
			vice_poll();
			sleep_us(500);
		}
		sleep_until(next);
	}
}
