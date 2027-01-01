/* The menu, see menu.h. Drawn by scope_menu_draw (common/scope/menu.c). */
#include "menu.h"

#include <stdio.h>
#include <string.h>

#include "brightness.h"
#include "programs.h"
#include "roms.h"
#include "settings.h"
#include "shelf.h"
#include "sid_bus.h"
#include "timesync.h"

const char *const scene_names[SCENE_COUNT] = {"test pattern", "digital clock", "analog clock",
                                              "CORE GUARD", "BEAM RUNNER", "RING DIVER", "SID TUNES", "WEB RADIO", "COMICS",
                                              "KIWI DES SCHICKSALS", "VIDEO", "GIANA SISTERS", "TRAILER", "BUBBLE BOBBLE", "VECTREX", "GAME BOY", "FROGGER", "BOULDER DASH", "THRUST", "SNES TUNES", "MOD TUNES", "crazy clock", "WEATHER"};

enum kind { SCENE, C64GAME, VXCART, GBCART, PROGRAM, DRIFT, SCREEN, EDGE, SIDCHIP, SOUND, SPEAKER, WIFI, CAL, SUB, BRIGHT, STICK, KICK };
struct item {
	const char *label;
	enum kind kind;
	unsigned scene;
};
/* The first page: the scenes and SETTINGS, which opens the second */
static const struct item main_items[] = {
	{"DIGITAL CLOCK", SCENE, SCENE_DIGITAL},
	{"ANALOG CLOCK", SCENE, SCENE_ANALOG},
	{"CRAZY CLOCK", SCENE, SCENE_CRAZY},
	{"WEATHER", SCENE, SCENE_WEATHER},
	{"CORE GUARD", SCENE, SCENE_CORE_GUARD},
	{"BEAM RUNNER", SCENE, SCENE_RUNNER},
	{"RING DIVER", SCENE, SCENE_RING_DIVER},
	{"C64", C64GAME, 0},                  /* the value: the game */
	{"VECTREX", VXCART, SCENE_VECTREX},   /* the value: the cartridge */
	{"GAME BOY", GBCART, SCENE_GAMEBOY},
	{"GAMES", PROGRAM, 0},                /* the value: which, a program of its own */
	{"KIWI DES SCHICKSALS", SCENE, SCENE_KIWI},
	{"SID TUNES", SCENE, SCENE_TUNES},
	{"SNES TUNES", SCENE, SCENE_SNES},
	{"MOD TUNES", SCENE, SCENE_MOD},
	{"WEB RADIO", SCENE, SCENE_RADIO},
	{"VIDEO", SCENE, SCENE_VIDEO},
	{"COMICS", SCENE, SCENE_COMICS},
	{"TRAILER", SCENE, SCENE_TRAILER},
	{"SETTINGS", SUB, 0},
};
static const struct item settings_items[] = {
	{"BRIGHTNESS", BRIGHT, 0},            /* NO I2C without a tube board that has it */
	{"SID CHIP", SIDCHIP, 0},
	{"SOUND", SOUND, 0},
	{"SPEAKER", SPEAKER, 0},
	{"TEST PATTERN", SCENE, SCENE_TEST},
	{"CALIBRATE", CAL, 0},
	{"DRIFT", DRIFT, 0},
	{"SCREEN", SCREEN, 0},
	{"SCREEN EDGE", EDGE, 0},
	{"WI-FI", WIFI, 0},
	{"USB STICK", STICK, 0},              /* filled from the server */
	{"SIDKICK", KICK, 0},                 /* its firmware from the server */
};
/* The C64's games, each a scene of its own */
static const struct { const char *name; enum scene scene; } c64_games[] = {
	{"GIANA SISTERS", SCENE_GIANA},
	{"BUBBLE BOBBLE", SCENE_BUBBLE},
	{"FROGGER", SCENE_FROGGER},
	{"BOULDER DASH", SCENE_BOULDER},
	{"THRUST", SCENE_THRUST},
};
static int c64_game;
static char game[BOOT_NAME];             /* of the programs (shelf.h) the one chosen here; "": not yet */

#define COUNT(a) ((int)(sizeof a / sizeof a[0]))
#define N_MAIN COUNT(main_items)
#define N_SETTINGS COUNT(settings_items)
_Static_assert(N_MAIN <= MENU_LINES_MAX && N_SETTINGS <= MENU_LINES_MAX, "MENU_LINES_MAX");

/* One page of the menu: its lines, the chosen one, the first on screen */
struct page {
	const char *title;
	const struct item *items;
	int n, sel, top;
};
static struct page pages[3] = {
	{"MENU", main_items, N_MAIN, 0, 0},
	{"SETTINGS", settings_items, N_SETTINGS, 0, 0},
	{0},                                  /* the scene's own: app */
};
#define APP (&pages[2])
static const struct menu_app *app;
static struct page *page = &pages[0];
static enum scene picked;
static bool knob, turning;               /* the encoder is in use; it changes the chosen line's value */

/* The one shown: the chosen one, else the one that starts at once, else the first; "": none is there */
static const char *shown(void)
{
	const char *const first = shelf_next("", 1), *n = first;

	if (shelf_there(game) || app_game_waits(game)) return game;
	do if (shelf_here(n)) return n; while (strcmp(n = shelf_next(n, 1), first));
	return first;
}
static void take(const char *name) { if (name != game) snprintf(game, sizeof game, "%s", name); }
const char *menu_game(void) { return game; }

void menu_reset(const struct menu_app *a)
{
	app = a;
	knob = turning = false;
	page = &pages[0];
	if (!a) return;
	page = APP;
	*page = (struct page){a->title, NULL, a->n, 0, 0};
	if (a->opened) a->opened();
}

bool menu_own(void) { return page == APP; }

bool menu_main(void)
{
	if (page != APP) return false;
	turning = false;
	page = &pages[0];
	return true;
}

/* Changes the value of an item by one step; false if it has none to change */
static bool change(enum kind k, int dir)
{
	switch (k) {
	case DRIFT: settings.drift = !settings.drift; return true;
	case SCREEN: settings.round = !settings.round; return true;
	case EDGE: settings.edge = settings_edge() ? 0 : SETTINGS_EDGE; return true;
	case SOUND:
		settings.sound_off = !settings.sound_off;
		sid_bus_mute(settings.sound_off);
		return true;
	case SPEAKER:
		settings.speaker_off = !settings.speaker_off;
		sid_bus_speaker(!settings.speaker_off);   /* heard at once */
		return true;
	case SIDCHIP: {
#ifdef SID_KICK
		int m = settings.sid_auto ? 2 : settings.sid8580;   /* 6581, 8580, AUTO */
		m = (m + dir + 3) % 3;
#else
		int m = !settings.sid8580;   /* the chip in the socket: no AUTO */
		(void)dir;
#endif
		settings.sid8580 = m == 1;
		settings.sid_auto = m == 2;
		return true;
	}
	default: return false;
	}
}

static enum menu_action press(enum menu_key k)
{
	if (page == APP) {
		if (!page->n) return k == MENU_BACK || k == MENU_OK ? MENU_CLOSE : MENU_NONE;
		switch (k) {
		case MENU_UP: page->sel = (page->sel + page->n - 1) % page->n; break;
		case MENU_DOWN: page->sel = (page->sel + 1) % page->n; break;
		case MENU_BACK: return MENU_CLOSE;
		default: app->change(page->sel, k == MENU_LEFT ? -1 : 1);
		}
		return MENU_NONE;
	}
	const struct item *it = &page->items[page->sel];

	switch (k) {
	case MENU_UP: page->sel = (page->sel + page->n - 1) % page->n; return MENU_NONE;
	case MENU_DOWN: page->sel = (page->sel + 1) % page->n; return MENU_NONE;
	case MENU_LEFT: case MENU_RIGHT:
		if (it->kind == C64GAME) {   /* (not stored) */
			c64_game = (c64_game + (k == MENU_RIGHT ? 1 : COUNT(c64_games) - 1)) % COUNT(c64_games);
			return MENU_NONE;
		}
		if (it->kind == VXCART) { roms_step(ROM_VECTREX, k == MENU_RIGHT ? 1 : -1); return MENU_NONE; }   /* (not stored) */
		if (it->kind == GBCART) { roms_step(ROM_GAMEBOY, k == MENU_RIGHT ? 1 : -1); return MENU_NONE; }
		if (it->kind == PROGRAM) {
			const char *const n = shown();
			if (!app_game_waits(n)) take(shelf_next(n, k == MENU_RIGHT ? 1 : -1));   /* else it is about to start */
			return MENU_NONE;
		}
		if (it->kind == BRIGHT) { brightness_set(brightness_level() + (k == MENU_RIGHT ? 1 : -1)); return MENU_NONE; }   /* kept in the DAC, not in the settings */
		return change(it->kind, k == MENU_RIGHT ? 1 : -1) ? MENU_SETTING : MENU_NONE;
	case MENU_OK:
		if (it->kind == C64GAME) { picked = c64_games[c64_game].scene; return MENU_SCENE; }
		if (it->kind == SCENE || it->kind == VXCART || it->kind == GBCART) { picked = it->scene; return MENU_SCENE; }
		if (it->kind == CAL) return MENU_CAL;
		if (it->kind == STICK) return settings.server[0] && sid_bus_wired() ? MENU_FILL : MENU_NONE;
		if (it->kind == KICK) return settings.server[0] && sid_bus_wired() ? MENU_SIDKICK : MENU_NONE;
		if (it->kind == BRIGHT) {
			if (brightness_there()) brightness_set(brightness_level() % BRIGHTNESS_MAX + 1);
			else brightness_look();   /* perhaps it has come */
			return MENU_NONE;
		}
		if (it->kind == PROGRAM) {
			take(shown());
			return *game ? MENU_GAME : MENU_NONE;
		}
		if (it->kind == SUB) {
			page = &pages[1];
			page->sel = page->top = 0;
			return MENU_NONE;
		}
		return change(it->kind, 1) ? MENU_SETTING : MENU_NONE;
	case MENU_BACK:
		if (page != &pages[0]) {   /* from SETTINGS back to the first page */
			page = &pages[0];
			return MENU_NONE;
		}
		return MENU_CLOSE;
	}
	return MENU_NONE;
}

enum menu_action menu_key(enum menu_key k)
{
	knob = turning = false;   /* the pad or a key */
	return press(k);
}

enum scene menu_scene(void) { return picked; }

static int page_lines(const char **title, struct scope_menu_line *lines, int *sel)
{
	static char val[N_MAIN > N_SETTINGS ? N_MAIN : N_SETTINGS][24];

	*title = page->title;
	*sel = page->sel;
	if (page == APP) {
		for (int i = 0; i < page->n; i++) {
			const char *const v = app->value(i);
			lines[i] = (struct scope_menu_line){app->labels[i], v, *v};
		}
		return page->n;
	}
	for (int i = 0; i < page->n; i++) {
		char *v = val[i];
		bool edit = true;

		switch (page->items[i].kind) {
		case C64GAME: snprintf(v, 24, "%s", c64_games[c64_game].name); break;
		case VXCART: snprintf(v, 24, "%s", roms_label(ROM_VECTREX)); break;
		case GBCART: snprintf(v, 24, "%s", roms_label(ROM_GAMEBOY)); break;
		case PROGRAM: {
			const char *const n = shown();
			const bool waits = app_game_waits(n);
			snprintf(v, 24, "%s", waits ? "LOADING" : *n ? shelf_title(n) : roms_reached() ? "NOT LOADED" : shelf_coming() ? "LOADING" : "NO SERVER");
			edit = !waits && *n && strcmp(shelf_next(n, 1), n);
			break;
		}
		case DRIFT: snprintf(v, 16, "%s", settings.drift ? "ON" : "OFF"); break;
		case SCREEN: snprintf(v, 16, "%s", settings.round ? "TUBE" : "SCOPE"); break;
		case EDGE: snprintf(v, 16, "%s", settings_edge() ? "ON" : "OFF"); break;
		case SIDCHIP: snprintf(v, 16, "%s", settings.sid_auto ? "AUTO" : settings.sid8580 ? "8580" : "6581"); break;
		case SOUND: snprintf(v, 16, "%s", settings.sound_off ? "OFF" : "ON"); break;
		case SPEAKER: snprintf(v, 16, "%s", settings.speaker_off ? "OFF" : "ON"); break;
		case BRIGHT:
			edit = brightness_there();
			if (edit) snprintf(v, 16, "%d", brightness_level());
			else snprintf(v, 16, "NO I2C");
			break;
		case WIFI: snprintf(v, 16, "%s", timesync_state()); edit = false; break;
		case STICK: case KICK: snprintf(v, 16, "%s", !sid_bus_wired() ? "NO SIDKICK" : settings.server[0] ? "UPDATE" : "NO SERVER"); edit = false; break;
		default: v[0] = 0; edit = false; break;
		}
		lines[i] = (struct scope_menu_line){page->items[i].label, v, edit};
	}
	return page->n;
}

int menu_lines(const char **title, struct scope_menu_line *lines, int *sel)
{
	const int n = page_lines(title, lines, sel);

	if (n && knob && !turning) lines[*sel].edit = false;   /* the arrows: only while turning changes it */
	return n;
}

/* ---- The encoder */
void menu_knob(void) { knob = true; }

enum menu_action menu_knob_turn(int dir)
{
	knob = true;
	if (turning) return press(dir > 0 ? MENU_RIGHT : MENU_LEFT);
	return press(dir > 0 ? MENU_DOWN : MENU_UP);
}

/* The chosen line has a value that is picked first, and then started */
static bool starts(void)
{
	if (page == APP) return false;
	const enum kind k = page->items[page->sel].kind;
	return k == C64GAME || k == VXCART || k == GBCART || k == PROGRAM;
}

enum menu_action menu_knob_push(void)
{
	struct scope_menu_line lines[MENU_LINES_MAX];
	const char *title;
	int sel;

	knob = true;
	if (turning) {
		turning = false;
		return starts() ? press(MENU_OK) : MENU_NONE;
	}
	if (page_lines(&title, lines, &sel) && lines[sel].edit && !(page == APP && app->press)) {
		turning = true;
		return MENU_NONE;
	}
	return press(MENU_OK);
}

bool menu_knob_done(void)
{
	const bool was = turning;

	knob = true;
	turning = false;
	return was;
}

static const char *hint(void)
{
	if (!knob) return page == APP ? "B BACK   MENU: MAIN MENU" : "A SELECT   B BACK";
	if (turning) return starts() ? "TURN: WHICH   PUSH: START" : "TURN: CHANGE   PUSH: OK";
	return page == APP ? "HOLD: MAIN MENU" : page == &pages[0] ? "PUSH: SELECT   HOLD: CLOSE" : "PUSH: SELECT   HOLD: BACK";
}

void menu_draw(struct scope_dl *dl)
{
	struct scope_menu_line lines[MENU_LINES_MAX];
	const char *title;
	int sel, n = menu_lines(&title, lines, &sel);

	if (page == APP && app->help) {         /* under the values, smaller */
		const float h = 0.06f;
		float y = n ? 0.52f - (float)n * 0.15f : 0.55f;
		for (const char *const *s = app->help; *s; s++, y -= 0.135f) scope_text(dl, *s, -0.85f + scope_text_width(*s, h) / 2, y, h);
	}
	if (!n) {
		scope_text(dl, title, 0, 0.83f, 0.13f);
		scope_text(dl, hint(), 0, -0.86f, 0.07f);
		return;
	}
	scope_menu_draw(dl, title, lines, n, sel, &page->top, hint());
}
