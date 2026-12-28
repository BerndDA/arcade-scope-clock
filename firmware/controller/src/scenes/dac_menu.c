/* See dac_menu.h */
#include "dac_menu.h"

#include <stddef.h>

#include "app.h"
#include "notes.h"
#include "sid_bus.h"

static bool dark[DAC_SCENES];
bool dac_led_on(enum dac_scene s) { return !dark[s]; }
void dac_led(enum dac_scene s, bool on)
{
	dark[s] = !on;
	static const enum scene scene[] = {SCENE_RADIO, SCENE_MOD, SCENE_GAMEBOY};
	if (app_scene() != scene[s]) return;
	if (s == DAC_GAMEBOY) sid_bus_sid_led(on);
	else sid_bus_dac_led(on);
}

static const char *const labels[] = {"SIDKICK LED"};

#ifdef SID_KICK
static const char *value(enum dac_scene s) { return dac_led_on(s) ? "ON" : "OFF"; }
static void change(enum dac_scene s)
{
	dac_led(s, !dac_led_on(s));
	notes_option(s == DAC_RADIO ? NOTE_RADIO_LED : s == DAC_MOD ? NOTE_MOD_LED : NOTE_GAMEBOY_LED);
}
#else
static const char *value(enum dac_scene s) { (void)s; return "NO SIDKICK"; }
static void change(enum dac_scene s) { (void)s; }
#endif
static const char *radio_value(int i) { (void)i; return value(DAC_RADIO); }
static const char *mod_value(int i) { (void)i; return value(DAC_MOD); }
static const char *gameboy_value(int i) { (void)i; return value(DAC_GAMEBOY); }
static void radio_change(int i, int dir) { (void)i; (void)dir; change(DAC_RADIO); }
static void mod_change(int i, int dir) { (void)i; (void)dir; change(DAC_MOD); }
static void gameboy_change(int i, int dir) { (void)i; (void)dir; change(DAC_GAMEBOY); }

static const char *const radio_help[] = {
	"THE LED FLASHES WITH THE MUSIC.",
	"OFF: DARK WHILE THE RADIO PLAYS",
	"",
	"L/R: ANOTHER STATION",
	"A: STOP OR PLAY", NULL};
static const char *const mod_help[] = {
	"THE LED FLASHES WITH THE MUSIC.",
	"OFF: DARK WHILE A SONG PLAYS",
	"",
	"L/R: ANOTHER SONG",
	"A: FROM ITS START", NULL};
static const char *const gameboy_help[] = {
	"THE LED FLASHES WITH THE MUSIC.",
	"OFF: DARK IN GAME BOY",
	"",
	"THE PAD IS THE GAME BOY'S:",
	"D-PAD, A, B, SELECT, START", NULL};
const struct menu_app radio_menu = {.title = "WEB RADIO", .n = 1, .labels = labels, .value = radio_value, .change = radio_change, .help = radio_help};
const struct menu_app mod_menu = {.title = "MOD TUNES", .n = 1, .labels = labels, .value = mod_value, .change = mod_change, .help = mod_help};
const struct menu_app gameboy_menu = {.title = "GAME BOY", .n = 1, .labels = labels, .value = gameboy_value, .change = gameboy_change, .help = gameboy_help};
