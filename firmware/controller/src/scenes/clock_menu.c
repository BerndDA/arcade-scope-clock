/* The clock faces' own menu, see clock_menu.h. Its values are kept on the server (notes.h), the face as the scene */
#include "clock_menu.h"

#include <stddef.h>

#include "app.h"
#include "cards.h"
#include "crazy.h"
#include "notes.h"
#include "settings.h"
#include "sound.h"

enum { FACE, HOURS, CHIMES, SOUNDS, LINES };
static const enum scene faces[] = {SCENE_DIGITAL, SCENE_ANALOG, SCENE_CRAZY};
static const char *const names[] = {"DIGITAL", "ANALOG", "CRAZY"};
static int face(void) { return app_scene() == SCENE_CRAZY ? 2 : app_scene() == SCENE_ANALOG; }
static const char *const labels[LINES] = {"FACE", "12 HOURS", "CHIMES", "SOUNDS"};

static const char *value(int i)
{
	switch (i) {
	case FACE: return names[face()];
	case HOURS: return settings.h12 ? "ON" : "OFF";
	case SOUNDS: return crazy_sounds_on() ? "ON" : "OFF";
	default: return sound_chimes() ? "ON" : "OFF";
	}
}

static void change(int i, int dir)
{
	switch (i) {
	case FACE: app_set_scene(faces[(face() + dir + 3) % 3], true); break;
	case HOURS:
		settings.h12 = !settings.h12;
		notes_option(NOTE_HOURS);
		card_scene(app_scene(), true);   /* the pad's card names them */
		break;
	case SOUNDS:
		crazy_sounds(!crazy_sounds_on());
		notes_option(NOTE_CRAZY);
		break;
	default:
		sound_set_chimes(!sound_chimes());
		notes_option(NOTE_CHIMES);
	}
}

static const char *const help[] = {
	"12 HOURS: THE DIGITAL FACE",
	"CHIMES: EACH QUARTER HOUR,",
	"IN THE GAMES, TOO",
	"SOUNDS: THE CRAZY FACE'S", NULL};
const struct menu_app clock_menu = {.title = "CLOCK", .n = LINES, .labels = labels, .value = value, .change = change, .help = help};
