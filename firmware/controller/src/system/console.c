/*
 * The serial console's line after @ (console.h): the clock's commands
 * (@wifi, @tz, @cal, @radio, ...) and the answers to their questions; and
 * the help. The single keys are main.c's.
 */
#include "console.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "beam.h"
#include "boot.h"
#include "calib.h"
#include "digi_play.h"
#include "files.h"
#include "fetch.h"
#include "gameboy_scene.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "mode.h"
#include "keep.h"
#include "notes.h"
#include "pico/stdlib.h"
#include "pad.h"
#include "radio.h"
#include "roms.h"
#include "settings.h"
#include "shelf.h"
#include "lines.h"
#include "sidtest.h"
#include "brightness.h"
#include "sid_bus.h"
#include "timesync.h"
#include "snes_tunes.h"
#include "mod_tunes.h"

#include <ctype.h>
#include <stdlib.h>

#ifdef SID_KICK
#define DIGI_DAC " [dac|fine|sid]"   /* the SIDKick's DAC mode (the default), our firmware's, or its SID */
#else
#define DIGI_DAC ""
#endif

void console_help(void)
{
	printf("\nArcade Scope Clock controller\n"
	       "  t  test pattern   d  digital clock   a  analog clock\n"
	       "  k  self-check of the output (records GP2..GP19)\n"
	       "  s  statistics     b  show the pad's reports     ?  this help\n"
	       "  m  menu on the scope: arrows choose and change, enter picks, q or m closes\n"
	       "  r  burn-in drift on/off\n"
	       "  v  VIDEO: a picture from the Mac over Wi-Fi (make ard)\n"
	       "  g  next game      arrows left/right, space: play (up arrow: fire)\n"
	       "     SID TUNES: left/right the tune, fire the next song (from the server, @server, or make tunes)\n"
	       "     SNES TUNES: left/right the song, fire the next game (from the server, @server, or make snes-tunes)\n"
	       "     MOD TUNES: left/right the song, fire from its start (from the server, @server)\n"
	       "     COMICS: left/right the comic, fire the next page (from the server, @server, or make comics)\n"
	       "     GIANA SISTERS: arrows left/right, space jumps (make giana loads it)\n"
	       "     BUBBLE BOBBLE: arrows left/right, space jumps and blows (make bubble loads it)\n"
	       "     FROGGER: arrows left/right, space hops up (make frogger loads it; down only on the pad)\n"
	       "     BOULDER DASH: arrows left/right, space starts; the rest only on the pad (make boulder loads it)\n"
	       "     THRUST: arrows left/right turn, space starts and thrusts; fire and shield only on the pad (make thrust loads it)\n"
	       "     VECTREX: arrows left/right the stick, space button 4 (make vectrex loads the ROMs; the cartridge in the menu)\n"
	       "     GAME BOY: arrows, x or space A, z B, enter Start, backspace Select (make gameboy loads the ROMs)\n"
	       "  Pad: Start = next clock face, game, SID TUNES or COMICS; left/right, A, B or up: play;\n"
	       "       Menu or Select: the menu (d-pad, A picks, B back)\n"
	       "  @  the clock, then enter: @ alone shows it, @18:30[:15] or @2026-12-24 [18:30] sets it\n"
	       "     @wifi  store a Wi-Fi network (the time comes from NTP, every hour)\n"
	       "     @sync  connect again now     @tz [POSIX TZ]  show or set the time zone\n"
	       "     @volume [0-14]  how loud everything is, by the SIDKick; the encoder, too\n"
	       "     @bright [1-10|code 0-4095]  the tube's brightness, on a tube board that has it over I2C\n"
	       "     @spot  the spot killer's test: 3 s without SYNC, the picture must go dark\n"
	       "     @scene [NAME|N]  the scenes, or straight into one (a game at once)\n"
	       "     @NAME  a program of its own by its name, as GAMES in the menu: @kart, @fzero, @doom, ... @games lists them\n"
	       "     @server [HOST[:PORT]|off]  where the games, tunes and comics come from (make serve on the Mac)\n"
	       "     @pad files  the gamepad's SD card first, if it has them: its Wi-Fi on, and its address (make pad)\n"
	       "     @fetch URL  a file from the server (make serve on the Mac) into RAM, and how fast it came\n"
	       "     @vectrex [NAME|N]  the Vectrex's cartridges, or VECTREX with one at once\n"
	       "     @snes N  SNES TUNES with song N of the server's list\n"
	       "     @mod N  MOD TUNES with song N of the server's list\n"
	       "     @gameboy [NAME|N]  the Game Boy's cartridges, or GAME BOY with one at once; @gameboy phase D: a double picture\n"
	       "     @gameboy strokes|picture  SUPER MARIO LAND drawn as strokes, or its screen as the other games'\n"
#ifdef WITH_CLIP
	       "     @digi [6581|8580] [16|22|32|44] [s0|s1|s2]" DIGI_DAC "  a sampled clip on the SID (again: stop)\n"
#endif
	       "     @radio  web radio on the SID: the stations and options; @radio N [options] plays one, @radio off\n"
	       "     @sidtest  voices, data bits and volume in turn, to find a bad bus line (again: stop)\n"
	       "     @sidline [BAUD]  what comes back from the SIDKick on GP1, for a second\n"
	       "     @sidpower  has the SIDKick power? If not, the lines to the scope and the SID rest; @sidpower on: on all the same\n"
	       "     @stick [BAUD] NAME  a file from the USB stick on the SIDKick, and how fast\n"
	       "     @fill  what is new on the server to the USB stick on the SIDKick\n"
	       "     @sidkick  new firmware for the SIDKick over the SID's bus: make update in firmware/sidkick says it\n"
	       "     @cal  calibrate the circle generator: arrows up/down choose SIZE, Y/X, PHASE or SETTLE,\n"
	       "           left/right change it (stored); @cal again: the test pattern; @cal reset\n"
	       "     @letters  the letters' brightness: left/right THIN (short strokes on fewer passes), up/down the\n"
	       "           list's length (slower passes: flicker); @letters again: the test pattern\n"
	       "     @strokes  lines lit only near their middle: OFF, THIN and WINDOW side by side; left/right the\n"
	       "           window's steps, up/down the list's length; @strokes again: the test pattern\n"
	       "     @tilt  tilted ellipses (an atom): left/right WAIT off/on for the cosine filter, up/down\n"
	       "           turning or standing; @tilt again: the test pattern\n"
	       "     @spiral  a spiral of quarter ellipses: left/right the DAC loads earlier/later (0.5 us),\n"
	       "           up/down the turns; @spiral again: the test pattern\n");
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

/* ---- The line after @: a command, or the answer to a question */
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

/* name starts with what (case ignored, at least one letter) */
static bool starts(const char *name, const char *what)
{
	if (!*what) return false;
	for (; *what; name++, what++)
		if (tolower((unsigned char)*name) != tolower((unsigned char)*what)) return false;
	return true;
}

/* @scene [NAME|N]: the scenes, or straight into one (a game at once, not in attract mode) */
static void scene_command(const char *a)
{
	if (!*a) {
		for (int i = 0; i < SCENE_COUNT; i++) printf("  %2d %s%s\n", i, scene_names[i], i == (int)app_scene() ? "  (now)" : "");
		return;
	}
	char *end;
	long n = strtol(a, &end, 10);
	int s = -1;
	if (end != a && !*end) s = n >= 0 && n < SCENE_COUNT ? (int)n : -1;
	else for (int i = 0; i < SCENE_COUNT && s < 0; i++) if (starts(scene_names[i], a)) s = i;
	if (s < 0) { printf("scene: no %s (@scene lists them)\n", a); return; }
	app_set_scene((enum scene)s, false);
}

/* @vectrex [NAME|N], @gameboy [NAME|N]: the cartridges, or the scene with one at once */
static void cart_command(const char *what, enum rom_kind k, enum scene s, const char *a)
{
	const int count = roms_count(k);
	if (!count) { printf("%s: no cartridges: %s\n", what, roms_label(k)); return; }
	if (!*a) {
		for (int i = 0; i < count; i++) printf("  %2d %s%s\n", i, roms_name(k, i), i == roms_chosen(k) ? "  (chosen)" : "");
		return;
	}
	char *end;
	long n = strtol(a, &end, 10);
	int c = -1;
	if (end != a && !*end) c = n >= 0 && n < count ? (int)n : -1;
	else for (int i = 0; i < count && c < 0; i++) if (starts(roms_name(k, i), a)) c = i;
	if (c < 0) { printf("%s: no %s (@%s lists them)\n", what, a, what); return; }
	roms_choose(k, c);
	app_set_scene(s, false);
}

/* @gameboy phase D: its lines' two ways over each other;
 * @gameboy strokes|picture: SUPER MARIO LAND's two ways */
static void gameboy_command(const char *a)
{
	if (!strcmp(a, "strokes") || !strcmp(a, "picture")) {
		gameboy_set_strokes(a[0] == 's');
		printf("gameboy: SUPER MARIO LAND %s (not stored)\n", a[0] == 's' ? "as strokes" : "as a picture, like the others");
		return;
	}
	if (!strncmp(a, "phase", 5) && (!a[5] || a[5] == ' ')) {
		if (a[5]) {   /* (by hand: strtof takes 4 KB of RAM) */
			char *end;
			const bool minus = a[6] == '-';
			long tenths = strtol(a + 6 + minus, &end, 10) * 10;
			if (end == a + 6 + minus || tenths < 0 || tenths > 200) { printf("gameboy: phase -20 .. 20 (degrees)\n"); return; }
			if (*end == '.' && isdigit((unsigned char)end[1])) tenths += end[1] - '0';
			gameboy_set_phase((float)(minus ? -tenths : tenths) / 10.0f);
		}
		const int p = (int)lroundf(gameboy_phase() * 10.0f);
		printf("gameboy: phase %s%d.%d (not stored)\n", p < 0 ? "-" : "", abs(p) / 10, abs(p) % 10);
		return;
	}
	cart_command("gameboy", ROM_GAMEBOY, SCENE_GAMEBOY, a);
}

/* @snes N: SNES TUNES with that song of the server's list */
static void snes_command(const char *a)
{
	if (!files_or_stick()) { printf("snes: no server (@server)\n"); return; }
	if (atoi(a) < 1) { printf("snes: @snes N plays song N of the list (spc.txt)\n"); return; }
	if (app_scene() == SCENE_SNES) app_set_scene(SCENE_DIGITAL, true);   /* it keeps its own place */
	snes_tunes_choose(atoi(a) - 1);
	app_set_scene(SCENE_SNES, false);
}

/* @mod N: the same for MOD TUNES */
static void mod_command(const char *a)
{
	if (!files_or_stick()) { printf("mod: no server (@server)\n"); return; }
	if (atoi(a) < 1) { printf("mod: @mod N plays song N of the list (mod.txt)\n"); return; }
	if (app_scene() == SCENE_MOD) app_set_scene(SCENE_DIGITAL, true);
	mod_tunes_choose(atoi(a) - 1);
	app_set_scene(SCENE_MOD, false);
}

/* @server [HOST[:PORT]|off]: where the games, tunes and comics come from (make serve) */
static void server_command(const char *a)
{
	if (*a) {
		char s[sizeof settings.server] = "";
		if (strcmp(a, "off")) {
			if (!strncmp(a, "http://", 7)) a += 7;
			size_t n = strlen(a);
			if (n && a[n - 1] == '/') n--;
			const char *port = memchr(a, ':', n);
			const size_t host = port ? (size_t)(port - a) : n;
			bool ok = host && n + (port ? 0 : 5) < sizeof s;
			for (size_t i = 0; i < host && ok; i++) ok = isalnum((unsigned char)a[i]) || a[i] == '.' || a[i] == '-';
			for (size_t i = host + 1; i < n && ok; i++) ok = isdigit((unsigned char)a[i]);
			if (ok && port) ok = n > host + 1 && n <= host + 6 && atoi(port + 1) > 0 && atoi(port + 1) < 65536;
			if (!ok) { printf("? @server mac.fritz.box, @server 192.168.178.20:8766, @server off\n"); return; }
			snprintf(s, sizeof s, "%.*s%s", (int)n, a, port ? "" : ":8766");
		}
		const enum scene was = app_scene();
		const bool uses = was == SCENE_TUNES || (mode_of(was) && was != SCENE_VIDEO);
		if (uses) app_set_scene(SCENE_DIGITAL, true);   /* it stops the old one's */
		copy(settings.server, sizeof settings.server, s);
		settings_save();
		roms_forget();
		if (uses) app_set_scene(was, true);
	}
	if (settings.server[0]) printf("server %s: the games, tunes and comics come from it\n", settings.server);
	else printf("no server: no games, tunes and comics (make serve on the Mac)\n");
}

/* @pad files: the gamepad's Wi-Fi on, and its address, for tools/pad_files.py */
static void pad_command(void)
{
	char host[32];
	enum files_find f;

	if (strcmp(timesync_state(), "CONNECTED") || !files_pad()) { printf("pad files: none (%s)\n", !files_pad() ? files_pad_why() : timesync_state()); return; }
	while ((f = files_pad_find(host, sizeof host)) == FILES_WAIT) {
		watchdog_update();
		sleep_ms(20);
	}
	if (f == FILES_AT) printf("pad files: http://%s/\n", host);
	else printf("pad files: none (%s)\n", files_pad_why());
}

/* @bright: what the tube board's DAC holds; N: a level, saved; code N: the DAC's own value, not saved */
static void bright_command(const char *a)
{
	char *end;
	const bool raw = !strncmp(a, "code ", 5);

	if (!brightness_look()) { printf("brightness: no tube board answers on I2C (GP14, GP15, address 0x60)\n"); return; }
	if (*a) {
		const char *from = raw ? a + 5 : a;
		const long v = strtol(from, &end, 10);
		if (end == from || *end || v < 0 || v > 4095 || !(raw ? brightness_raw((int)v) : brightness_set((int)v))) {
			printf("? @bright, @bright 1 to %d, @bright code 0 to 4095 (0: the brightest)\n", BRIGHTNESS_MAX);
			return;
		}
		if (!raw) brightness_save();
	}
	printf("brightness %d of %d (DAC %d%s)\n", brightness_level(), BRIGHTNESS_MAX, brightness_code(), raw ? ", not saved" : "");
}

/* @volume: of all sound by the SIDKick, as the encoder turns it (volume.h) */
static void volume_command(const char *a)
{
#ifdef SID_KICK
	char *end;
	const long v = strtol(a, &end, 10);

	if (*a && (*end || v < 0 || v > SID_BUS_LOUDEST)) {
		printf("? @volume, @volume 0 to %d\n", SID_BUS_LOUDEST);
		return;
	}
	if (*a) {
		sid_bus_set_volume((int)v);
		notes_option(NOTE_VOLUME);
	}
	printf("volume %d of %d\n", sid_bus_volume(), SID_BUS_LOUDEST);
#else
	(void)a;
	printf("volume: only with a SIDKick\n");
#endif
}

/* @spot: SYNC held low at the pin for a while, everything else goes on. The picture is still drawn (nothing burns
 * in), so only the circle generator's spot killer can darken it. A timer ends it, whatever the main loop does */
#define SPOT_MS 3000
#define SYNC_GPIO (PIN_ORBIT_BASE + 2)
static volatile bool spot_on;

static int64_t spot_end(alarm_id_t id, void *user)
{
	(void)id, (void)user;
	gpio_set_outover(SYNC_GPIO, GPIO_OVERRIDE_NORMAL);
	spot_on = false;
	return 0;
}

/* Does SYNC go high within three orbits? */
static bool sync_runs(void)
{
	const uint64_t end = time_us_64() + 100;

	while (time_us_64() < end) if (gpio_get(SYNC_GPIO)) return true;
	return false;
}

static void spot_command(void)
{
	if (spot_on) { printf("spot killer: the test is running\n"); return; }
	if (!sync_runs()) { printf("spot killer: no SYNC on GP%d, no test\n", SYNC_GPIO); return; }
	spot_on = true;
	if (add_alarm_in_ms(SPOT_MS, spot_end, NULL, true) <= 0) { spot_on = false; printf("spot killer: no timer free\n"); return; }
	gpio_set_outover(SYNC_GPIO, GPIO_OVERRIDE_LOW);
	busy_wait_us(5);
	printf("spot killer: SYNC %s for %d s: dark now, then the picture again = it works\n", sync_runs() ? "STILL RUNS" : "off", SPOT_MS / 1000);
}

static void games_command(void)
{
	const char *const first = shelf_next("", 1), *n = first;

	if (!*first) { printf("no game in the flash, none on the stick or the server%s\n", roms_reached() ? " (make image in its folder, then make stick or make serve)" : roms_may_come() ? ": not asked yet, or no answer" : ", no answer"); return; }
	do printf("  %-8s  %s%s\n", n, shelf_title(n), shelf_here(n) ? " (in the flash)" : shelf_whole(n) ? " (over the clock)" : ""); while (strcmp(n = shelf_next(n, 1), first));
}
/* @jack; false: there is none of that name */
static bool game_command(const char *s)
{
	char name[BOOT_NAME];
	const size_t n = strlen(s);

	if (!n || n >= sizeof name) return false;
	for (size_t i = 0; i < n; i++) if (!isalnum((unsigned char)s[i])) return false;
	for (size_t i = 0; i <= n; i++) name[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
	if (!shelf_there(name) && !(shelf_coming() && isalpha((unsigned char)*s))) return false;
	app_game(name);
	return true;
}
static void command(const char *s)
{
	if (!strncmp(s, "volume", 6) && (!s[6] || s[6] == ' ')) { volume_command(s[6] ? s + 7 : ""); return; }
	keep_leave();   /* it may want the SID */
	if (!strncmp(s, "bright", 6) && (!s[6] || s[6] == ' ')) { bright_command(s[6] ? s + 7 : ""); return; }
	if (!strcmp(s, "spot")) { spot_command(); return; }
	if (!strcmp(s, "pad files")) { pad_command(); return; }
	if (!strncmp(s, "server", 6) && (!s[6] || s[6] == ' ')) { server_command(s[6] ? s + 7 : ""); return; }
	if (!strncmp(s, "snes", 4) && (!s[4] || s[4] == ' ')) { snes_command(s[4] ? s + 5 : ""); return; }
	if (!strncmp(s, "mod", 3) && (!s[3] || s[3] == ' ')) { mod_command(s[3] ? s + 4 : ""); return; }
	if (!strncmp(s, "gameboy", 7) && (!s[7] || s[7] == ' ')) { gameboy_command(s[7] ? s + 8 : ""); return; }
	if (!strncmp(s, "scene", 5) && (!s[5] || s[5] == ' ')) { scene_command(s[5] ? s + 6 : ""); return; }
	if (!strncmp(s, "vectrex", 7) && (!s[7] || s[7] == ' ')) { cart_command("vectrex", ROM_VECTREX, SCENE_VECTREX, s[7] ? s + 8 : ""); return; }
	if (!strncmp(s, "fetch ", 6)) { fetch_command(s + 6); return; }
	if (!strcmp(s, "games")) { games_command(); return; }
	if (!strcmp(s, "wifi")) { ask(LINE_SSID, "Wi-Fi network (SSID; empty forgets it): "); return; }
	if (!strcmp(s, "sidpower") || !strcmp(s, "sidpower on")) { lines_command(s[8] ? s + 9 : ""); return; }
	if (!strncmp(s, "sidline", 7) && (!s[7] || s[7] == ' ')) { sidline_command(s[7] ? (unsigned)atoi(s + 8) : 0); return; }
	if (!strcmp(s, "sidkick") || !strcmp(s, "sidkick update")) { app_sidkick(); return; }
	if (!strcmp(s, "fill")) { app_fill(); return; }
	if (!strncmp(s, "stick", 5) && (!s[5] || s[5] == ' ')) { app_stick(s[5] ? s + 6 : ""); return; }
	if (!strcmp(s, "sidtest")) {
		if (app_scene() == SCENE_TUNES || app_scene() == SCENE_RADIO || app_scene() == SCENE_TRAILER || mode_of(app_scene())) printf("sidtest: not in SID TUNES, WEB RADIO, TRAILER, COMICS, VIDEO or a game (they have the SID)\n");
		else sidtest_command();
		return;
	}
	if (!strncmp(s, "digi", 4) && (!s[4] || s[4] == ' ')) {
		sidtest_stop();
		if (app_scene() == SCENE_TUNES || app_scene() == SCENE_TRAILER || mode_of(app_scene())) printf("digi: not in SID TUNES, TRAILER, COMICS, VIDEO or a game (they have the SID)\n");
		else digi_command(s[4] ? s + 5 : "");
		return;
	}
	if (!strncmp(s, "radio", 5) && (!s[5] || s[5] == ' ')) {
		sidtest_stop();
		if (app_scene() == SCENE_TUNES || app_scene() == SCENE_TRAILER || mode_of(app_scene())) printf("radio: not in SID TUNES, TRAILER, COMICS, VIDEO or a game (they have the SID or the memory)\n");
		else {
			uint8_t was = settings.station;
			radio_command(s + 5);
			if (settings.station != was) notes_station();
		}
		return;
	}
	if (!strncmp(s, "cal", 3) && (!s[3] || s[3] == ' ')) {
		if (!strcmp(s + 3, " reset")) {
			app_cal_reset();
		} else if (s[3]) {
			printf("? @cal, @cal reset\n");
		} else if (app_cal()) {
			app_set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		} else {
			app_cal_enter();
		}
		return;
	}
	if (!strcmp(s, "strokes")) {
		if (app_strokes()) app_set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		else app_strokes_enter();
		return;
	}
	if (!strcmp(s, "spiral")) {
		if (app_spirals()) app_set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		else app_spirals_enter();
		return;
	}
	if (!strcmp(s, "tilt")) {
		if (app_tilted()) app_set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		else app_tilted_enter();
		return;
	}
	if (!strcmp(s, "letters")) {
		if (app_letters()) app_set_scene(SCENE_TEST, true);   /* off again: the test pattern */
		else app_letters_enter();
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

	if (game_command(s)) return;      /* the last: no game takes a command's name */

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

void console_start(void)
{
	line_len = 0;
	line_kind = LINE_CMD;
	putchar('@');
}

bool console_key(int c)
{
	static char line[80];

	if (line_len < 0) return false;
	/* echoed (the password as *), ends with enter */
	if (c == '\r' || c == '\n') {
		printf("\n");
		line[line_len] = 0;
		line_len = -1;
		enum line_kind k = line_kind;
		line_kind = LINE_CMD;
		if (k == LINE_CMD) command(line);
		else line_answer(k, line);
	} else if ((c == 8 || c == 127) && line_len > 0) {
		line_len--;
		printf("\b \b");
	} else if (c >= ' ' && line_len < (int)sizeof line - 1) {
		line[line_len++] = (char)c;
		putchar(line_kind == LINE_PASS ? '*' : c);
	}
	return true;
}
