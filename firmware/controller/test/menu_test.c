/* The menu's GAMES: which it offers, with a server and without, by shelf.c (make check) */
#include <stdio.h>
#include <string.h>

#include "help.h"
#include "menu.h"
#include "programs.h"
#include "settings.h"
#include "sid_bus.h"
#include "timesync.h"
#include "../src/system/files.h"
#include "../src/system/roms.h"
#include "../src/system/shelf.h"

struct settings settings;
static const char *waits = "";
static bool reached;                    /* the server answers */
/* Its list. NEWGAME8: one that nothing in the clock knows */
static struct { const char *name, *title; bool there; uint32_t size; } on_server[] = {
	{"CLOCK", "", true, 1500000}, {"DOOM", "DOOM", true, 3818664}, {"FZERO", "F-ZERO", true, 1700000}, {"KART", "MARIO KART", true, 1700000}, {"NEWGAME8", "", true, 5000},
};
#define ON_SERVER 5
static int entry(int i) { for (int k = 0; k < ON_SERVER; k++) if (on_server[k].there && !i--) return k; return -1; }
static int entry_of(const char *name) { for (int k = 0; k < ON_SERVER; k++) if (on_server[k].there && !strcmp(on_server[k].name, name)) return k; return -1; }

const char *roms_label(enum rom_kind k) { (void)k; return ""; }
void roms_step(enum rom_kind k, int dir) { (void)k; (void)dir; }
static bool kick;
bool sid_bus_wired(void) { return kick; }
void sid_bus_mute(bool on) { (void)on; }
void sid_bus_speaker(bool on) { (void)on; }
bool roms_firmware(const char *name) { return entry_of(name) >= 0; }
bool roms_program(const char *name, uint32_t *size, uint32_t *crc) { const int k = entry_of(name); if (k >= 0) { *size = on_server[k].size; *crc = 0; } return k >= 0; }
const char *roms_title(const char *name) { const int k = entry_of(name); return k < 0 ? "" : on_server[k].title; }
int roms_count(enum rom_kind k) { int n = 0; (void)k; while (entry(n) >= 0) n++; return n; }
const char *roms_name(enum rom_kind k, int i) { (void)k; return on_server[entry(i)].name; }
bool files_any(void) { return true; }
static bool known;
bool roms_known(void) { return known; }
bool roms_reached(void) { return reached; }
bool roms_may_come(void) { return !known; }
const char *timesync_state(void) { return "CONNECTED"; }
bool app_game_waits(const char *name) { return *name && !strcmp(waits, name); }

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
static const char *label = "GAMES";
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
static void starts(const char *game, const char *what)
{
	const enum menu_action a = menu_key(MENU_OK);
	if (!*game ? a != MENU_NONE : a != MENU_GAME || strcmp(menu_game(), game)) { printf("%s: starts something else\n", what); bad++; }
}

int main(void)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	for (int i = 0; i < MENU_LINES_MAX && (menu_lines(&title, l, &sel), strcmp(l[sel].label, "GAMES")); i++) menu_key(MENU_DOWN);

	/* no server */
	for (int k = 0; k < ON_SERVER; k++) on_server[k].there = false;
	line("NO SERVER", false, "no network");
	strcpy(settings.ssid, "home");
	line("LOADING", false, "the list comes");
	starts("", "the list comes");
	known = true;
	line("NO SERVER", false, "nothing there");
	starts("", "nothing there");
	shelf_flash("WOLF", "WOLFENSTEIN");
	line("WOLFENSTEIN", false, "one in the flash, no server");
	menu_key(MENU_RIGHT);
	line("WOLFENSTEIN", false, "right");
	starts("WOLF", "in the flash");
	shelf_flash("OLDER", "");
	line("OLDER", false, "one without a title");
	/* and with one */
	reached = true;
	shelf_flash("FZERO", "");
	for (int k = 0; k < ON_SERVER; k++) on_server[k].there = true;
	line("F-ZERO", true, "the server is there");            /* never the clock itself */
	menu_key(MENU_RIGHT);
	line("MARIO KART", true, "right");
	menu_key(MENU_RIGHT);
	line("NEWGAME8", true, "one nobody knows");
	starts("NEWGAME8", "one nobody knows");
	menu_key(MENU_RIGHT);
	line("DOOM", true, "right, round");
	if (!shelf_whole("DOOM") || shelf_whole("KART") || shelf_whole("NOTHERE")) { printf("what lies over the clock\n"); bad++; }
	starts("DOOM", "from the server");
	on_server[0].there = false;
	line("F-ZERO", true, "no clock for the way back from Doom");
	menu_key(MENU_LEFT);
	line("NEWGAME8", true, "left, round");
	on_server[0].there = true;
	shelf_flash("JACK", "JACK IN THE DARK");
	menu_key(MENU_RIGHT);
	menu_key(MENU_LEFT);
	menu_key(MENU_LEFT);
	line("MARIO KART", true, "to and fro");
	for (int i = 0; i < 2; i++) menu_key(MENU_RIGHT);
	line("JACK IN THE DARK", true, "in the flash, and not on the server");
	menu_key(MENU_LEFT);
	waits = "NEWGAME8";
	line("LOADING", false, "it waits");
	menu_key(MENU_LEFT);
	line("LOADING", false, "no other meanwhile");
	waits = "";
	reached = false;
	line("JACK IN THE DARK", false, "the server went away");
	starts("JACK", "the server went away");
	shelf_flash("", "");
	reached = true;
	for (int k = 0; k < ON_SERVER; k++) on_server[k].there = false;
	line("NOT LOADED", false, "none on the server");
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
	/* the encoder: turning chooses; a push on a line with values lets it turn them, the next one starts the game */
	strcpy(settings.ssid, "home");
	for (int k = 0; k < ON_SERVER; k++) on_server[k].there = true;
	shelf_flash("FZERO", "");
	menu_reset(NULL);
	menu_knob();
	#define AT(what) for (int i = 0; i < MENU_LINES_MAX && (menu_lines(&title, l, &sel), strcmp(l[sel].label, what)); i++) menu_knob_turn(1)
	#define VALUE (menu_lines(&title, l, &sel), l[sel].value)
	AT("GAMES");
	if (strcmp(l[sel].label, "GAMES") || l[sel].edit) { printf("encoder: not at GAMES, or arrows already\n"); bad++; }
	char first[24];
	snprintf(first, sizeof first, "%s", VALUE);
	if (menu_knob_push() != MENU_NONE || (menu_lines(&title, l, &sel), !l[sel].edit)) { printf("encoder: GAMES doesn't turn\n"); bad++; }
	if (menu_knob_turn(1) != MENU_NONE || !strcmp(first, VALUE) || strcmp(l[sel].label, "GAMES")) { printf("encoder: no other game\n"); bad++; }
	menu_knob_turn(-1);
	if (strcmp(first, VALUE)) { printf("encoder: not back at the game\n"); bad++; }
	if (menu_knob_push() != MENU_GAME) { printf("encoder: doesn't start the game\n"); bad++; }
	menu_knob_push();
	if (!menu_knob_done() || menu_knob_done() || (menu_lines(&title, l, &sel), l[sel].edit)) { printf("encoder: held doesn't end it\n"); bad++; }
	/* a line without values: at once */
	AT("ANALOG CLOCK");
	if (menu_knob_push() != MENU_SCENE || menu_scene() != SCENE_ANALOG) { printf("encoder: not the analog clock\n"); bad++; }
	/* a setting: turning changes it, the push keeps it */
	AT("SETTINGS");
	menu_knob_push();
	AT("USB STICK");
	const int stick = sel;
	menu_lines(&title, l, &sel);
	if (strcmp(l[stick].value, "NO SIDKICK") || menu_knob_push() != MENU_NONE) { printf("the stick without a SIDKick\n"); bad++; }
	kick = true;
	strcpy(settings.server, "mac");
	menu_lines(&title, l, &sel);
	if (strcmp(l[stick].value, "UPDATE") || menu_knob_push() != MENU_FILL) { printf("the stick's update\n"); bad++; }
	AT("SIDKICK");
	if (menu_lines(&title, l, &sel), strcmp(l[sel].value, "UPDATE") || menu_knob_push() != MENU_SIDKICK) { printf("the SIDKick's update\n"); bad++; }
	AT("DRIFT");
	const bool drift = settings.drift;
	if (menu_knob_push() != MENU_NONE || settings.drift != drift || menu_knob_turn(1) != MENU_SETTING || settings.drift == drift) { printf("encoder: not the drift\n"); bad++; }
	if (menu_knob_push() != MENU_NONE || settings.drift == drift) { printf("encoder: the push changes the drift\n"); bad++; }
	menu_knob_turn(1);
	if (menu_lines(&title, l, &sel), !strcmp(l[sel].label, "DRIFT")) { printf("encoder: doesn't go on\n"); bad++; }
	/* the pad takes over: its arrows are there again */
	menu_knob_turn(-1); menu_knob_push();
	menu_key(MENU_DOWN); menu_key(MENU_UP);
	if (menu_lines(&title, l, &sel), !l[sel].edit || menu_knob_done()) { printf("encoder: still on after the pad\n"); bad++; }
	/* RESET is a button: two pushes, and turning doesn't do it; a help page closes */
	menu_reset(&help_cal);
	const int resets = cal_resets;
	menu_knob_push(); menu_knob_turn(1);
	if (cal_resets != resets) { printf("encoder: reset by turning\n"); bad++; }
	menu_knob_push();
	if (cal_resets != resets + 1) { printf("encoder: no reset\n"); bad++; }
	menu_reset(&help_letters);
	if (menu_knob_turn(1) != MENU_NONE || menu_knob_push() != MENU_CLOSE) { printf("encoder: a help page\n"); bad++; }
	if (!bad) printf("menu_test: ok\n");
	return bad != 0;
}
