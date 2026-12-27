/* See dac_menu.h */
#include "dac_menu.h"

#include <stddef.h>

#include "notes.h"
#include "sid_bus.h"

static const char *const labels[] = {"SIDKICK LED"};

static const char *value(int i)
{
	(void)i;
#ifdef SID_KICK
	return sid_bus_dac_led_on() ? "ON" : "OFF";
#else
	return "NO SIDKICK";
#endif
}

static void change(int i, int dir)
{
	(void)i; (void)dir;
#ifdef SID_KICK
	sid_bus_dac_led(!sid_bus_dac_led_on());   /* seen at once */
	notes_option(NOTE_LED);
#endif
}

static const char *const radio_help[] = {
	"THE LED FLASHES WITH THE MUSIC.",
	"OFF: HERE AND IN MOD TUNES",
	"",
	"L/R: ANOTHER STATION",
	"A: STOP OR PLAY", NULL};
static const char *const mod_help[] = {
	"THE LED FLASHES WITH THE MUSIC.",
	"OFF: HERE AND IN WEB RADIO",
	"",
	"L/R: ANOTHER SONG",
	"A: FROM ITS START", NULL};
const struct menu_app radio_menu = {.title = "WEB RADIO", .n = 1, .labels = labels, .value = value, .change = change, .help = radio_help};
const struct menu_app mod_menu = {.title = "MOD TUNES", .n = 1, .labels = labels, .value = value, .change = change, .help = mod_help};
