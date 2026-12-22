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
#include "cards.h"
#include "console.h"
#include "app.h"
#include "letters.h"
#include "strokes.h"
#include "tilted.h"
#include "spirals.h"
#include "files.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"
#include "game.h"
#include "boulder.h"
#include "bubble.h"
#include "frogger.h"
#include "vectrex_scene.h"
#include "gameboy_scene.h"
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
static bool strokes;   /* @strokes: lines lit only where the beam runs fastest, instead */
static bool tilted;    /* @tilt: tilted ellipses, the atom */
static bool spirals;   /* @spiral: a spiral of quarter ellipses */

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

/* Scenes that need the SID for themselves or the C64's RAM: not while VICE plays (vice.h) */
static bool needs_sid(enum scene s) { return s == SCENE_TRAILER || s == SCENE_TUNES || s == SCENE_RADIO || s == SCENE_VIDEO || s == SCENE_GIANA || s == SCENE_BUBBLE || s == SCENE_FROGGER || s == SCENE_BOULDER || s == SCENE_VECTREX || s == SCENE_GAMEBOY; }

/* A new scene; a game starts in attract mode (it plays itself until fire),
 * or at once when picked in the menu. The scene comes back after a restart
 * (not the test pattern, VIDEO, the trailer or GAME BOY, which would switch
 * itself on with nobody there). */
static void set_scene(enum scene s, bool attract)
{
	if (vice_active() && needs_sid(s)) {
		printf("%s: not while VICE has the SID\n", scene_names[s]);
		return;
	}
	cal = false;
	letters = false;
	strokes = false;
	tilted = false;
	spirals = false;
	if (scene == SCENE_VIDEO) video_leave();   /* first: it gives back the memory of the lists and SID TUNES */
	else if (s == SCENE_VIDEO) before_video = scene;
	if (scene == SCENE_RADIO && s != SCENE_RADIO) radio_leave();
	if (scene == SCENE_GIANA) giana_leave();
	if (scene == SCENE_BUBBLE) bubble_leave();
	if (scene == SCENE_FROGGER) frogger_leave();
	if (scene == SCENE_BOULDER) boulder_leave();
	if (scene == SCENE_VECTREX) vectrex_leave();
	if (scene == SCENE_GAMEBOY) gameboy_leave();   /* it gives back the memory of the lists and the C64 */
	if (scene == SCENE_TRAILER) sound_stop();
	else if (s == SCENE_TRAILER) before_trailer = scene == SCENE_TEST || scene == SCENE_VIDEO ? SCENE_DIGITAL : scene;
	if (scene == SCENE_TUNES && s != SCENE_TUNES) {
		tunes_leave();
		sound_resume();
	}
	if ((s == SCENE_TUNES || s == SCENE_RADIO || s == SCENE_GIANA || s == SCENE_BUBBLE || s == SCENE_FROGGER || s == SCENE_BOULDER || s == SCENE_VECTREX || s == SCENE_GAMEBOY || s == SCENE_TRAILER) && s != scene) sidtest_stop();   /* they take the SID */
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
	if (s == SCENE_FROGGER) {
		digi_stop();
		frogger_enter(attract);
	}
	if (s == SCENE_BOULDER) {
		digi_stop();
		boulder_enter(attract);
	}
	if (s == SCENE_VECTREX) {
		digi_stop();   /* also @radio: it has the C64's RAM */
		vectrex_enter(attract);
	}
	if (s == SCENE_GAMEBOY) {
		digi_stop();   /* @radio: it has the C64's RAM */
		gameboy_enter();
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
	card_scene(s, attract);
	if (s != SCENE_TEST && s != SCENE_VIDEO && s != SCENE_TRAILER && s != SCENE_GAMEBOY && settings.scene != s) {
		settings.scene = (uint8_t)s;
		save_later();
	}
}

/* Start on the pad: the clock faces and the games in turn (the test pattern only by key, GAME BOY only from the
 * menu: Start is the Game Boy's there) */
static void next_scene(void)
{
	enum scene s = scene;

	do s = s == SCENE_TEST || s + 1 == SCENE_COUNT ? SCENE_DIGITAL : (enum scene)(s + 1);
	while (s == SCENE_GAMEBOY || (vice_active() && needs_sid(s)) || (s == SCENE_GIANA && !giana_there()) || (s == SCENE_BUBBLE && !bubble_there()) || (s == SCENE_FROGGER && !frogger_there()) || (s == SCENE_BOULDER && !boulder_there()) || (s == SCENE_VECTREX && !vectrex_there()));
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
	scope_dl_gain(dl, 1.0f, 1.0f);   /* the C64's games have their own, and a round edge */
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

/* ---- @cal or CALIBRATE in the menu: the circle generator's calibration (calib.c) */
static void cal_enter(void)
{
	set_scene(SCENE_TEST, true);
	cal = true;
	card_cal();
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
	card_letters();
	letters_print();
}

/* ---- @strokes: lines lit only near their middle, against OFF and THIN (strokes.c) */
static void strokes_enter(void)
{
	set_scene(SCENE_TEST, true);
	strokes = true;
	card_strokes();
	strokes_print();
}

/* ---- @spiral: a spiral of quarter ellipses, the DAC loads' timing (spirals.c) */
static void spirals_enter(void)
{
	set_scene(SCENE_TEST, true);
	spirals = true;
	card_spirals();
	spirals_print(&cfg);
}

static void spirals_key(int c)
{
	if (spirals_arrow(c)) {   /* the loads moved */
		calib_cfg(&cfg);
		beam_set_cfg(&cfg);
	}
	spirals_print(&cfg);
}

/* ---- @tilt: tilted ellipses, waiting for the cosine filter on or off (tilted.c) */
static void tilted_enter(void)
{
	set_scene(SCENE_TEST, true);
	tilted = true;
	card_tilted();
	tilted_print();
}

static void key(int c)
{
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
		if (strokes && !menu_open) {
			strokes_arrow(c);
			return;
		}
		if (tilted && !menu_open) {
			tilted_arrow(c);
			return;
		}
		if (spirals && !menu_open) {
			spirals_key(c);
			return;
		}
		if (menu_open) {
			if (c == 'A') menu_input(MENU_UP);
			else if (c == 'B') menu_input(MENU_DOWN);
			else if (c == 'C') menu_input(MENU_RIGHT);
			else if (c == 'D') menu_input(MENU_LEFT);
			return;
		}
		if (gameboy_key(c, true)) return;
		uint32_t until = ms_now() + KEY_HOLD_MS;
		if (c == 'D') hold_left = until;
		else if (c == 'C') hold_right = until;
		else if (c == 'A') hold_fire = until;
		return;
	}
	if (console_key(c)) return;   /* a line after @ */
	if (c == 27) { esc = 1; return; }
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
	if (!menu_open && gameboy_key(c, false)) return;
	switch (c) {
	case 'm': open_menu(); break;
	case '@': console_start(); break;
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
		if (video_playing() || gameboy_playing()) printf("selfcheck: not while a video or the Game Boy plays\n");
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
	case '?': case 'h': console_help(); break;
	default: break;
	}
}

/* A list to draw into: the drift, and the tube's edge and size */
static int last_n, last_orbits;   /* for the statistics */
static float last_ox, last_oy;

/* make build WINDOW=n: text's lines lit only near their middle (scope_dl.text_window, @strokes' WINDOW) */
#ifndef SCOPE_WINDOW
#define SCOPE_WINDOW 0
#endif
#ifndef SCOPE_WINDOW_BRIGHT
#define SCOPE_WINDOW_BRIGHT 1.0f
#endif

static struct scope_dl *list_begin(void)
{
	struct scope_dl *dl = beam_frame_begin();
	float ox = 0, oy = 0;

	if (settings.drift && (scene != SCENE_TEST || menu_open)) drift(&ox, &oy);
	scope_dl_begin(dl, ox, oy);
	scope_dl_round(dl, settings.round ? SCOPE_TUBE_R : 0.0f);   /* the tube cuts the picture round */
	if (settings.round) scope_dl_gain(dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);   /* and sizes it (the DG7-74A) */
	else scope_dl_gain(dl, 1.0f, 1.0f);   /* a scope: as drawn */
	/* Text lit only near its lines' middles: in the scenes and the menu, not on the setup pages
	 * (the test pattern, @cal, @letters, @strokes); the games' own lines stay as they are */
	if ((scene != SCENE_TEST || menu_open) && SCOPE_WINDOW > 0) {
		dl->text_window = SCOPE_WINDOW;
		dl->text_bright = SCOPE_WINDOW_BRIGHT;   /* make build WINDOW_BRIGHT=1.5 */
	}
	last_ox = ox;
	last_oy = oy;
	return dl;
}

/* To the output and the viewer */
static void list_end(struct scope_dl *dl)
{
	if (!(scene == SCENE_TEST && (letters || strokes) && !menu_open)) scope_dl_thin_limit(dl, SCOPE_THIN_MAX_ORBITS);   /* @letters: unlimited, to see the flicker */
	last_n = dl->n;
	last_orbits = scope_dl_orbits(dl);
	beam_frame_publish(dl);
	viewer_frame(dl, ((scene == SCENE_TUNES || scene == SCENE_RADIO) && !menu_open ? VIEWER_TUNES : 0) |
	                 VIEWER_SCREEN | (settings.round ? VIEWER_ROUND : 0) |
	                 VIEWER_CHIP | (sid_bus_8580() ? VIEWER_8580 : 0) |
#ifdef SCOPE_TUBE_DG7_74A
	                 VIEWER_DG7_74A
#else
	                 0
#endif
	);
}

/* ---- For the console (app.h) */
enum scene app_scene(void) { return scene; }
void app_set_scene(enum scene s, bool attract) { set_scene(s, attract); }
void app_save_later(void) { save_later(); }
bool app_cal(void) { return cal; }
void app_cal_enter(void) { cal_enter(); }
void app_cal_apply(void)
{
	calib_cfg(&cfg);
	beam_set_cfg(&cfg);
}
bool app_letters(void) { return letters; }
void app_letters_enter(void) { letters_enter(); }
bool app_strokes(void) { return strokes; }
void app_strokes_enter(void) { strokes_enter(); }
bool app_tilted(void) { return tilted; }
void app_tilted_enter(void) { tilted_enter(); }
bool app_spirals(void) { return spirals; }
void app_spirals_enter(void) { spirals_enter(); }

/* A hard fault: the SDK's handler stops at a breakpoint, which without a debugger locks the core up
 * (the screen dark, the LED off, and the watchdog doesn't get it out). Instead: where it happened
 * into the watchdog's scratch registers 0-3 (the SDK leaves those to us; 4-7 are the bootrom's), then
 * start again at once; main() prints it. Map the PC with arm-none-eabi-addr2line -e build/scope_clock.elf */
#define FAULT_MAGIC 0xFA0173EDu

void __attribute__((used)) fault_note(const uint32_t *frame, uint32_t exc_lr)
{
	watchdog_hw->scratch[0] = FAULT_MAGIC;
	watchdog_hw->scratch[1] = frame[6];   /* the stacked PC */
	watchdog_hw->scratch[2] = frame[5];   /* the stacked LR */
	watchdog_hw->scratch[3] = get_core_num() | (exc_lr & 0xFFu) << 8;
	watchdog_reboot(0, 0, 0);
	for (;;) tight_loop_contents();
}

void __attribute__((naked)) isr_hardfault(void)
{
	__asm volatile(
		"mov r1, lr\n"
		"movs r0, #4\n"
		"tst r0, r1\n"            /* EXC_RETURN bit 2: which stack held the frame */
		"beq 1f\n"
		"mrs r0, psp\n"
		"b fault_note\n"
		"1: mrs r0, msp\n"
		"b fault_note\n");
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
	sid_bus_speaker(!settings.speaker_off);   /* before the start-up enables the amplifier */
	sid_bus_init();
	sound_init();
	files_init();
	bool wifi = timesync_init();
	sleep_ms(1500);     /* time for a serial monitor to attach after the USB reset */
	console_help();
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
	if (watchdog_hw->scratch[0] == FAULT_MAGIC) {
		printf("started again after a hard fault: core %lu, pc %08lx, lr %08lx (exc_return ..%02lx)\n",
		       (unsigned long)(watchdog_hw->scratch[3] & 0xFF), (unsigned long)watchdog_hw->scratch[1],
		       (unsigned long)watchdog_hw->scratch[2], (unsigned long)(watchdog_hw->scratch[3] >> 8 & 0xFF));
		watchdog_hw->scratch[0] = 0;
	} else if (watchdog_caused_reboot()) printf("started again by the watchdog: the main loop had stopped\n");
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
			const bool gb = gameboy_playing();   /* SELECT and START are the Game Boy's */
			if (pressed & (PAD_MENU | (scene == SCENE_VECTREX || gb ? 0 : PAD_SELECT))) open_menu();   /* (a Vectrex button there) */
			else if ((pressed & PAD_START) && !gb) next_scene();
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
			if (strokes) {   /* the d-pad: the window and the list's length */
				if (repeat(&rep_u, pad.up, now)) strokes_arrow('A');
				if (repeat(&rep_d, pad.down, now)) strokes_arrow('B');
				if (repeat(&rep_r, pad.right, now)) strokes_arrow('C');
				if (repeat(&rep_l, pad.left, now)) strokes_arrow('D');
			}
			if (tilted) {   /* the d-pad: WAIT, turning */
				if (repeat(&rep_u, pad.up, now)) tilted_arrow('A');
				if (repeat(&rep_d, pad.down, now)) tilted_arrow('B');
				if (repeat(&rep_r, pad.right, now)) tilted_arrow('C');
				if (repeat(&rep_l, pad.left, now)) tilted_arrow('D');
			}
			if (spirals) {   /* the d-pad: the loads' timing, the turns */
				if (repeat(&rep_u, pad.up, now)) spirals_key('A');
				if (repeat(&rep_d, pad.down, now)) spirals_key('B');
				if (repeat(&rep_r, pad.right, now)) spirals_key('C');
				if (repeat(&rep_l, pad.left, now)) spirals_key('D');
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
		if (scene == SCENE_FROGGER) frogger_update(menu_open, in, wait_release ? (struct pad_state){0} : pad);
		if (scene == SCENE_BOULDER) boulder_update(menu_open, in, wait_release ? (struct pad_state){0} : pad);
		if (scene == SCENE_VECTREX) vectrex_update(menu_open, in, wait_release ? (struct pad_state){0} : pad);
		if (scene == SCENE_GAMEBOY) gameboy_update(menu_open, wait_release ? (struct pad_state){0} : pad);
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
		if (!video_playing() && !gameboy_playing()) {   /* they draw themselves, and have the lists' memory */
			struct scope_dl *dl = list_begin();
			if (menu_open) {
				menu_draw(dl);
				card_menu();
			}
			else if (scene == SCENE_TEST && cal) calib_draw(dl);
			else if (scene == SCENE_TEST && letters) letters_draw(dl);
			else if (scene == SCENE_TEST && strokes) strokes_draw(dl);
			else if (scene == SCENE_TEST && tilted) tilted_draw(dl);
			else if (scene == SCENE_TEST && spirals) spirals_draw(dl);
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
			else if (scene == SCENE_FROGGER) frogger_draw(dl);
			else if (scene == SCENE_BOULDER) boulder_draw(dl);
			else if (scene == SCENE_VECTREX) vectrex_draw(dl);
			else if (scene == SCENE_GAMEBOY) gameboy_draw(dl);   /* (no ROM: why) */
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
			if (scene == SCENE_VECTREX) printf("vectrex: %s\n", vectrex_stats());
			if (gameboy_playing()) printf("gameboy: %s\n", gameboy_stats());
			if (scene == SCENE_GIANA || scene == SCENE_BUBBLE || scene == SCENE_FROGGER || scene == SCENE_BOULDER) {
				struct sid_bus_stats sb;
				sid_bus_get_stats(&sb, true);
				printf("game: %s; SID bus: %lu writes, latest %lu us late, %lu dropped\n", scene == SCENE_GIANA ? giana_stats() : scene == SCENE_BUBBLE ? bubble_stats() : scene == SCENE_FROGGER ? frogger_stats() : boulder_stats(), (unsigned long)sb.writes,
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
		if (gameboy_playing()) {   /* its frames come at their own times, 59.7 a second; at least one look a pass */
			do {
				if (gameboy_poll()) {   /* strokes: an ordinary list */
					struct scope_dl *dl = list_begin();
					gameboy_strokes_draw(dl);
					if (pad_picture_due()) pad_picture_take(dl);
					if (pad.connected) ble_mark(dl);
					list_end(dl);
				}
				sleep_us(200);
			} while (gameboy_playing() && !time_reached(next));
			if (absolute_time_diff_us(next, get_absolute_time()) > 100000) next = get_absolute_time();   /* nothing to catch up on */
		}
		while (vice_active() && !time_reached(next)) {   /* VICE's writes come all the time */
			vice_poll();
			sleep_us(500);
		}
		if (absolute_time_diff_us(next, get_absolute_time()) > 1000000) next = get_absolute_time();   /* an upload (files.c): nothing to catch up on */
		sleep_until(next);
	}
}
