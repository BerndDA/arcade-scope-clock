/* The clock faces' own menu, see clock_menu.h. Its values are kept on the server (notes.h), the face as the scene */
#include "clock_menu.h"

#include <stddef.h>

#include "app.h"
#include "cards.h"
#include "notes.h"
#include "settings.h"
#include "sound.h"

enum { FACE, HOURS, CHIMES, LINES };
static const char *const labels[LINES] = {"FACE", "12 HOURS", "CHIMES"};

static const char *value(int i)
{
	switch (i) {
	case FACE: return app_scene() == SCENE_ANALOG ? "ANALOG" : "DIGITAL";
	case HOURS: return settings.h12 ? "ON" : "OFF";
	default: return sound_chimes() ? "ON" : "OFF";
	}
}

static void change(int i, int dir)
{
	(void)dir;   /* two values each */
	switch (i) {
	case FACE: app_set_scene(app_scene() == SCENE_ANALOG ? SCENE_DIGITAL : SCENE_ANALOG, true); break;
	case HOURS:
		settings.h12 = !settings.h12;
		notes_option(NOTE_HOURS);
		card_scene(app_scene(), true);   /* the pad's card names them */
		break;
	default:
		sound_set_chimes(!sound_chimes());
		notes_option(NOTE_CHIMES);
	}
}

static const char *const help[] = {
	"12 HOURS: THE DIGITAL FACE",
	"CHIMES: EACH QUARTER HOUR,",
	"IN THE GAMES, TOO", NULL};
const struct menu_app clock_menu = {.title = "CLOCK", .n = LINES, .labels = labels, .value = value, .change = change, .help = help};
