/*
 * Host preview: the controller's menu as the beam would draw it: the first
 * page at its top and at SETTINGS, and the SETTINGS page (make preview:
 * build-host/menu-1..3.png), and the
 * calibration picture of @cal (build-host/cal.png) and @strokes (build-host/strokes.svg, docs/strokes.png). The clock, the Wi-Fi
 * state and the settings are stand-ins.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "calib.h"
#include "help.h"
#include "menu.h"
#include "programs.h"
#include "settings.h"
#include "sid_bus.h"
#include "strokes.h"
#include "timesync.h"
#include "volume.h"

/* The menu's cartridges */
#include "../src/system/roms.h"
const char *roms_label(enum rom_kind k) { return k == ROM_VECTREX ? "MINE STORM" : "TETRIS"; }
void roms_step(enum rom_kind k, int dir) { (void)k; (void)dir; }
bool sid_bus_wired(void) { return false; }
void sid_bus_mute(bool on) { (void)on; }

struct settings settings = {.drift = true, .round = true};

bool roms_known(void) { return true; }
bool roms_reached(void) { return true; }
bool app_game_waits(const char *name) { (void)name; return false; }
const char *shelf_title(const char *name) { return name; }
const char *shelf_next(const char *from, int dir) { (void)dir; return *from == 'M' ? "F-ZERO" : "MARIO WORLD"; }
bool shelf_there(const char *name) { return *name; }
bool shelf_here(const char *name) { return *name == 'M'; }
bool shelf_coming(void) { return false; }
const char *timesync_state(void) { return "CONNECTED"; }
void sid_bus_speaker(bool on) { (void)on; }

static struct scope_dl dl;

#include "svg.h"

void app_cal_reset(void) {}
#include "cards.h"
#include "crazy.h"
bool crazy_sounds_on(void) { return false; }
void crazy_sounds(bool on) { (void)on; }
#include "clock_menu.h"
#include "notes.h"
#include "sound.h"
enum scene app_scene(void) { return SCENE_DIGITAL; }
void app_set_scene(enum scene s, bool attract) { (void)s; (void)attract; }
void card_scene(enum scene s, bool attract) { (void)s; (void)attract; }
bool sound_chimes(void) { return true; }
void sound_set_chimes(bool on) { (void)on; }
void notes_option(enum note_option o) { (void)o; }
int sid_bus_volume(void) { return 9; }
void sid_bus_set_volume(int v) { (void)v; }
static const char *own_value(int i) { (void)i; return "RANDOM"; }

int main(void)
{
	const int px = 800;
	for (int s = 0; s < 16; s++) {
		if (s == 1) menu_key(MENU_UP);   /* the first page's last line: SETTINGS */
		if (s == 2) menu_key(MENU_OK);   /* its page */
		scope_dl_begin(&dl, 0, 0);
		char name[64];
		if (s < 3) {
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-%d.svg", s + 1);
		} else if (s == 15) {            /* the digital clock with the volume's bar */
			const struct scope_time t = {.year = 2027, .month = 1, .day = 1, .wday = 5, .hour = 18, .min = 30, .sec = 15, .set = true};
			scope_scene_digital(&dl, &t, false);
			volume_draw(&dl);
			snprintf(name, sizeof name, "build-host/volume.svg");
		} else if (s > 12) {             /* by the encoder: at GAMES, then turning its value */
			if (s == 13) {
				struct scope_menu_line l[MENU_LINES_MAX];
				const char *title;
				int sel;
				menu_reset(NULL);
				while (menu_lines(&title, l, &sel), strcmp(l[sel].label, "GAMES")) menu_knob_turn(1);
			} else menu_knob_push();
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-knob-%d.svg", s - 12);
		} else if (s == 12) {
			menu_reset(&clock_menu);
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-clock.svg");
		} else if (s > 6) {
			static const struct menu_app *const pages[] = {&help_cal, &help_letters, &help_strokes, &help_tilted, &help_spirals};
			menu_reset(pages[s - 7]);
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/help-%d.svg", s - 6);
		} else if (s == 6) {             /* a scene's own page, as SNES TUNES' */
			static const char *const labels[] = {"ORDER"};
			static const char *const help[] = {"RANDOM: EACH SONG ONCE, MIXED", "IN ORDER: GAME BY GAME", "", "L/R: THE SONG", "A: ANOTHER GAME", NULL};
			static const struct menu_app own = {.title = "SNES TUNES", .n = 1, .labels = labels, .value = own_value, .help = help};
			menu_reset(&own);
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-own.svg");
		} else if (s == 3) {
			calib_draw(&dl);
			snprintf(name, sizeof name, "build-host/cal.svg");
		} else if (s == 5) {
			static const float tune[8] = {60, 64, 67, 72, 71, 67, 64, 62};
			struct scope_snes t = {.title = "Song's title", .game = "Its game", .loaded = -1.0f, .index = 4, .count = 18, .seconds = 73, .length = 198};
			for (int k = 0; k <= 260; k++) {          /* five seconds of a made-up song */
				t.now = 73.0f + (float)k * 0.02f;
				for (int i = 0; i < 8; i++) {
					const int step = 10 + 4 * i, at = k % step;
					const bool drum = i > 5;
					t.voice[i] = (struct scope_snes_voice){drum ? -1.0f : tune[(k / step + i) & 7] + (float)(i % 3 * 12 - 12),
					                                       (at < step - 3 || drum) && (i < 4 || drum) ? expf(-(float)at * (drum ? 0.4f : 0.05f)) * (1.0f - 0.1f * (float)i) : 0.0f, (float)(i % 3 - 1) * 0.6f, !at};
				}
				scope_dl_begin(&dl, 0, 0);
				scope_scene_snes(&dl, &t);
			}
			snprintf(name, sizeof name, "build-host/snes.svg");
		} else {
			strokes_draw(&dl);
			scope_dl_begin(&dl, 0, 0);
			strokes_draw(&dl);   /* the second time with the first one's orbits at its foot */
			snprintf(name, sizeof name, "build-host/strokes.svg");
		}
		if (!svg_list(name, &dl, px)) return 1;
		printf("%s: %d shapes, %d orbits\n", name, dl.n, scope_dl_orbits(&dl));
	}
	return 0;
}
