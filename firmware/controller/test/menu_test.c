/* The menu's SNES line: which games it offers, with a server and without (make check) */
#include <stdio.h>
#include <string.h>

#include "help.h"
#include "menu.h"
#include "programs.h"
#include "settings.h"
#include "sid_bus.h"
#include "timesync.h"
#include "../src/system/roms.h"

struct settings settings;
static unsigned here, waits = BOOT_NONE;
static bool reached, coming;            /* the server answers; its list is still to come */
static bool on_server[8];

const char *roms_label(enum rom_kind k) { (void)k; return ""; }
void roms_step(enum rom_kind k, int dir) { (void)k; (void)dir; }
void sid_bus_mute(bool on) { (void)on; }
void sid_bus_speaker(bool on) { (void)on; }
bool roms_firmware(const char *name) { (void)name; return false; }
bool roms_known(void) { return reached; }
bool roms_reached(void) { return reached; }
const char *timesync_state(void) { return "CONNECTED"; }
bool app_game_here(unsigned game) { return here == game; }
bool app_game_there(unsigned game) { return here == game || (reached && on_server[game]); }
bool app_game_may(unsigned game) { return app_game_there(game) || coming; }
bool app_game_waits(unsigned game) { return waits == game; }

#include "clock_menu.h"
#include "notes.h"
#include "sound.h"
#include "cards.h"
#include "crazy.h"
static enum scene face = SCENE_DIGITAL;
static bool chimes = true;
static int noted_options;
static bool crazy_on;
bool crazy_sounds_on(void) { return crazy_on; }
void crazy_sounds(bool on) { crazy_on = on; }
enum scene app_scene(void) { return face; }
void app_set_scene(enum scene s, bool attract) { (void)attract; face = s; }
void card_scene(enum scene s, bool attract) { (void)s; (void)attract; }
bool sound_chimes(void) { return chimes; }
void sound_set_chimes(bool on) { chimes = on; }
void notes_option(enum note_option o) { noted_options |= o; }
void sid_bus_dac_led(bool on) { (void)on; }
static bool sid_led = true;
void sid_bus_sid_led(bool on) { sid_led = on; }
#define SID_KICK
#include "../src/scenes/dac_menu.c"
#undef SID_KICK
static int bad, cal_resets;
void app_cal_reset(void) { cal_resets++; }
/* A help page: fits beside the round edge, its letters are in the font, and few enough orbits for a list */
static void fits(const struct menu_app *a)
{
	static struct scope_dl dl;
	int lines = 0;
	for (const char *const *s = a->help; *s; s++, lines++) {
		if (scope_text_width(*s, 0.06f) > 1.72f) { printf("%s: too long: %s\n", a->title, *s); bad++; }
		if (strspn(*s, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 !?.:'-,/") != strlen(*s)) { printf("%s: a letter the font hasn't: %s\n", a->title, *s); bad++; }
	}
	menu_reset(a);
	scope_dl_begin(&dl, 0, 0);
	menu_draw(&dl);
	if (lines + a->n > 8 || dl.n >= SCOPE_DL_MAX || scope_dl_orbits(&dl) > 625) { printf("%s: %d lines, %d shapes, %d orbits\n", a->title, lines, dl.n, scope_dl_orbits(&dl)); bad++; }
	if (!a->n && (menu_key(MENU_DOWN) != MENU_NONE || menu_key(MENU_RIGHT) != MENU_NONE || menu_key(MENU_OK) != MENU_CLOSE)) { printf("%s: its keys\n", a->title); bad++; }
}
static int own_values[2];
static const char *own_value(int i) { static char s[2][8]; snprintf(s[i], 8, "%d", own_values[i]); return s[i]; }
static void own_change(int i, int dir) { own_values[i] += dir; }
static const char *label = "SNES";
static void line(const char *value, bool arrows, const char *what)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	menu_lines(&title, l, &sel);
	if (strcmp(l[sel].label, label) || strcmp(l[sel].value, value) || l[sel].edit != arrows) {
		printf("%s: %s \"%s\"%s, not \"%s\"%s\n", what, l[sel].label, l[sel].value, l[sel].edit ? " with arrows" : "", value, arrows ? " with arrows" : "");
		bad++;
	}
}
static void starts(unsigned game, const char *what)
{
	const enum menu_action a = menu_key(MENU_OK);
	if (game == BOOT_NONE ? a != MENU_NONE : a != MENU_GAME || menu_game() != game) { printf("%s: starts something else\n", what); bad++; }
}

int main(void)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	for (int i = 0; i < MENU_LINES_MAX && (menu_lines(&title, l, &sel), strcmp(l[sel].label, "SNES")); i++) menu_key(MENU_DOWN);

	here = BOOT_FZERO;
	line("F-ZERO", false, "no server");
	menu_key(MENU_RIGHT);
	line("F-ZERO", false, "no server, right");
	starts(BOOT_FZERO, "no server");
	reached = on_server[BOOT_KART] = on_server[BOOT_FZERO] = on_server[BOOT_MWORLD] = true;
	line("F-ZERO", true, "the server is there");
	menu_key(MENU_RIGHT);
	line("MARIO WORLD", true, "right");
	menu_key(MENU_RIGHT);
	line("MARIO KART", true, "right, round");
	menu_key(MENU_LEFT);
	line("MARIO WORLD", true, "left, round");
	starts(BOOT_MWORLD, "from the server");
	waits = BOOT_MWORLD;
	line("LOADING", false, "it waits");
	menu_key(MENU_LEFT);
	line("LOADING", false, "no other meanwhile");
	waits = BOOT_NONE;
	reached = false;
	line("F-ZERO", false, "the server went away");
	starts(BOOT_FZERO, "the server went away");
	reached = true;
	on_server[BOOT_MWORLD] = false;
	menu_key(MENU_RIGHT);
	line("MARIO KART", true, "one isn't on the server");
	here = BOOT_NONE;
	reached = false;
	line("NO SERVER", false, "nothing there");
	starts(BOOT_NONE, "nothing there");
	coming = true;
	line("LOADING", false, "the list comes");
	coming = false;
	reached = true;
	memset(on_server, 0, sizeof on_server);
	line("NOT LOADED", false, "none on the server");
	/* Wolfenstein, a line of its own below */
	menu_key(MENU_DOWN);
	label = "WOLFENSTEIN";
	line("NOT LOADED", false, "Wolfenstein isn't on the server");
	starts(BOOT_NONE, "Wolfenstein isn't on the server");
	on_server[BOOT_WOLF] = true;
	line("", false, "Wolfenstein on the server");
	starts(BOOT_WOLF, "Wolfenstein on the server");
	reached = false;
	line("NO SERVER", false, "Wolfenstein without a server");
	here = BOOT_WOLF;
	starts(BOOT_WOLF, "Wolfenstein in the flash");
	here = BOOT_NONE;
	/* Jack in the Dark, the next */
	menu_key(MENU_DOWN);
	label = "JACK IN THE DARK";
	reached = true;
	line("NOT LOADED", false, "Jack isn't on the server");
	on_server[BOOT_JACK] = true;
	starts(BOOT_JACK, "Jack on the server");
	/* a scene's own page: first, then the clock's, then closed; its values are its own */
	static const char *const labels[] = {"ONE", "TWO"};
	static const struct menu_app own = {.title = "OWN", .n = 2, .labels = labels, .value = own_value, .change = own_change};
	menu_reset(&own);
	if (!menu_own() || menu_lines(&title, l, &sel) != 2 || strcmp(title, "OWN") || strcmp(l[1].label, "TWO") || strcmp(l[1].value, "0")) { printf("not its own page\n"); bad++; }
	menu_key(MENU_DOWN);
	if (menu_key(MENU_OK) != MENU_NONE || menu_key(MENU_RIGHT) != MENU_NONE || menu_key(MENU_LEFT) != MENU_NONE || own_values[1] != 1 || own_values[0]) { printf("its values: %d %d\n", own_values[0], own_values[1]); bad++; }
	if (menu_key(MENU_BACK) != MENU_CLOSE) { printf("back doesn't close it\n"); bad++; }
	if (!menu_main() || menu_own() || (menu_lines(&title, l, &sel), strcmp(title, "MENU"))) { printf("not on to the clock's\n"); bad++; }
	if (menu_main()) { printf("the clock's leads to the clock's\n"); bad++; }
	menu_reset(NULL);
	if (menu_own() || menu_main() || menu_key(MENU_BACK) != MENU_CLOSE) { printf("without its own it is another menu\n"); bad++; }
	static const struct menu_app *const pages[] = {&help_cal, &help_letters, &help_strokes, &help_tilted, &help_spirals, &clock_menu};
	for (unsigned i = 0; i < sizeof pages / sizeof *pages; i++) fits(pages[i]);
	/* RESET: only the second press, and not one from before the page was closed */
	menu_reset(&help_cal); menu_key(MENU_OK);
	menu_reset(&help_cal); menu_key(MENU_OK); menu_key(MENU_LEFT); menu_key(MENU_OK);
	if (cal_resets) { printf("reset by one press\n"); bad++; }
	menu_key(MENU_OK); menu_key(MENU_OK);
	if (cal_resets != 1) { printf("%d resets\n", cal_resets); bad++; }
	/* the clock's: the face, 12 hours, the chimes, each there and back; the last two are noted, the face as the scene */
	menu_reset(&clock_menu);
	menu_key(MENU_OK);
	if (face != SCENE_ANALOG || noted_options) { printf("not the analog face\n"); bad++; }
	menu_key(MENU_RIGHT);
	if (face != SCENE_CRAZY) { printf("not the crazy face\n"); bad++; }
	menu_key(MENU_RIGHT); menu_key(MENU_LEFT); menu_key(MENU_LEFT); menu_key(MENU_LEFT);
	menu_key(MENU_DOWN); menu_key(MENU_RIGHT);
	if (face != SCENE_DIGITAL || !settings.h12 || noted_options != NOTE_HOURS) { printf("not 12 hours\n"); bad++; }
	menu_key(MENU_DOWN); menu_key(MENU_RIGHT);
	if (chimes || noted_options != (NOTE_HOURS | NOTE_CHIMES) || (menu_lines(&title, l, &sel), strcmp(l[2].value, "OFF"))) { printf("the chimes aren't off\n"); bad++; }
	menu_key(MENU_LEFT);
	menu_key(MENU_DOWN); menu_key(MENU_OK);
	if (!crazy_on || noted_options != (NOTE_HOURS | NOTE_CHIMES | NOTE_CRAZY)) { printf("no crazy sounds\n"); bad++; }
	if (!chimes) { printf("the chimes aren't on again\n"); bad++; }
	/* WEB RADIO's and MOD TUNES': a value for each */
	fits(&radio_menu); fits(&mod_menu); fits(&gameboy_menu);
	noted_options = 0;
	if (!dac_led_on(DAC_RADIO)) dac_led(DAC_RADIO, true);
	if (!dac_led_on(DAC_MOD)) dac_led(DAC_MOD, true);
	menu_reset(&radio_menu);
	menu_key(MENU_OK);
	if (dac_led_on(DAC_RADIO) || !dac_led_on(DAC_MOD) || noted_options != NOTE_RADIO_LED || (menu_lines(&title, l, &sel), strcmp(l[0].value, "OFF"))) { printf("the radio's LED isn't off\n"); bad++; }
	menu_reset(&mod_menu);
	if (menu_lines(&title, l, &sel), strcmp(l[0].value, "ON")) { printf("MOD TUNES' LED is off, too\n"); bad++; }
	menu_key(MENU_RIGHT);
	menu_reset(&radio_menu);
	menu_key(MENU_LEFT);
	if (!dac_led_on(DAC_RADIO) || dac_led_on(DAC_MOD) || noted_options != (NOTE_RADIO_LED | NOTE_MOD_LED)) { printf("the LEDs aren't independent\n"); bad++; }
	/* GAME BOY's: seen at once only while it is on */
	menu_reset(&gameboy_menu);
	face = SCENE_DIGITAL;
	if (dac_led_on(DAC_GAMEBOY)) menu_key(MENU_OK);
	if (dac_led_on(DAC_GAMEBOY) || !sid_led || !(noted_options & NOTE_GAMEBOY_LED)) { printf("GAME BOY's LED: wrong in another scene\n"); bad++; }
	face = SCENE_GAMEBOY;
	menu_key(MENU_OK);
	menu_key(MENU_OK);
	if (dac_led_on(DAC_GAMEBOY) || sid_led || dac_led_on(DAC_MOD)) { printf("GAME BOY's LED isn't off\n"); bad++; }
	if (!bad) printf("menu_test: ok\n");
	return bad != 0;
}
