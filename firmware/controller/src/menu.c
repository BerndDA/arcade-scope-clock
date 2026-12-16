/* The menu, see menu.h. Drawn by scope_menu_draw (common/scope/menu.c). */
#include "menu.h"

#include <stdio.h>

#include "settings.h"
#include "timesync.h"

const char *const scene_names[SCENE_COUNT] = {"test pattern", "digital clock", "analog clock",
                                              "CORE GUARD", "BEAM RUNNER", "RING DIVER", "SID TUNES", "WEB RADIO", "COMICS",
                                              "KIWI DES SCHICKSALS", "VIDEO", "GIANA SISTERS", "TRAILER", "BUBBLE BOBBLE"};

enum kind { SCENE, HOUR, MINUTE, DAY, MONTH, YEAR, H12, DRIFT, SCREEN, SIDCHIP, WIFI, CAL };
struct item {
	const char *label;
	enum kind kind;
	enum scene scene;
};
static const struct item items[] = {
	{"DIGITAL CLOCK", SCENE, SCENE_DIGITAL},
	{"ANALOG CLOCK", SCENE, SCENE_ANALOG},
	{"CORE GUARD", SCENE, SCENE_CORE_GUARD},
	{"BEAM RUNNER", SCENE, SCENE_RUNNER},
	{"RING DIVER", SCENE, SCENE_RING_DIVER},
	{"GIANA SISTERS", SCENE, SCENE_GIANA},
	{"BUBBLE BOBBLE", SCENE, SCENE_BUBBLE},
	{"KIWI DES SCHICKSALS", SCENE, SCENE_KIWI},
	{"SID TUNES", SCENE, SCENE_TUNES},
	{"WEB RADIO", SCENE, SCENE_RADIO},
	{"VIDEO", SCENE, SCENE_VIDEO},
	{"COMICS", SCENE, SCENE_COMICS},
	{"TRAILER", SCENE, SCENE_TRAILER},
	{"HOUR", HOUR, 0},
	{"MINUTE", MINUTE, 0},
	{"DAY", DAY, 0},
	{"MONTH", MONTH, 0},
	{"YEAR", YEAR, 0},
	{"12 HOURS", H12, 0},
	{"DRIFT", DRIFT, 0},
	{"SCREEN", SCREEN, 0},
	{"SID CHIP", SIDCHIP, 0},
	{"WI-FI", WIFI, 0},
	{"TEST PATTERN", SCENE, SCENE_TEST},
	{"CALIBRATE", CAL, 0},
};
#define N_ITEMS ((int)(sizeof items / sizeof items[0]))

static int sel, top;
static enum scene picked;

static int days_in_month(int m, int y)
{
	static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

	return m == 2 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) ? 29 : d[m - 1];
}

/* One step of the time or date; the hour or minute start the seconds at 0 */
static bool change_time(enum kind k, int dir)
{
	struct scope_time t;

	clock_now(&t);
	if (!t.set) t = (struct scope_time){.year = 2026, .month = 1, .day = 1};
	switch (k) {
	case HOUR: t.hour = (t.hour + dir + 24) % 24; t.sec = 0; break;
	case MINUTE: t.min = (t.min + dir + 60) % 60; t.sec = 0; break;
	case DAY: {
		int n = days_in_month(t.month, t.year);
		t.day = (t.day - 1 + dir + n) % n + 1;
		break;
	}
	case MONTH: t.month = (t.month - 1 + dir + 12) % 12 + 1; break;
	case YEAR:
		t.year += dir;
		if (t.year < 2000) t.year = 2099;   /* OK steps forward and wraps */
		if (t.year > 2099) t.year = 2000;
		break;
	default: return false;
	}
	/* Month or year: the day may not exist in the new month (31 March to February) */
	if (t.day > days_in_month(t.month, t.year)) t.day = days_in_month(t.month, t.year);
	clock_set_local(t.year, t.month, t.day, t.hour, t.min, t.sec);
	return true;
}

/* Changes the value of an item by one step; false if it has none to change */
static bool change(enum kind k, int dir)
{
	switch (k) {
	case H12: settings.h12 = !settings.h12; return true;
	case DRIFT: settings.drift = !settings.drift; return true;
	case SCREEN: settings.round = !settings.round; return true;
	case SIDCHIP: {
#ifdef SID_KICK
		int m = settings.sid_auto ? 2 : settings.sid8580;   /* 6581, 8580, AUTO */
		m = (m + dir + 3) % 3;
#else
		int m = !settings.sid8580;   /* the chip in the socket: no AUTO */
#endif
		settings.sid8580 = m == 1;
		settings.sid_auto = m == 2;
		return true;
	}
	case HOUR: case MINUTE: case DAY: case MONTH: case YEAR: return change_time(k, dir);
	default: return false;
	}
}

enum menu_action menu_key(enum menu_key k)
{
	const struct item *it = &items[sel];

	switch (k) {
	case MENU_UP: sel = (sel + N_ITEMS - 1) % N_ITEMS; return MENU_NONE;
	case MENU_DOWN: sel = (sel + 1) % N_ITEMS; return MENU_NONE;
	case MENU_LEFT: case MENU_RIGHT: return change(it->kind, k == MENU_RIGHT ? 1 : -1) ? MENU_SETTING : MENU_NONE;
	case MENU_OK:
		if (it->kind == SCENE) { picked = it->scene; return MENU_SCENE; }
		if (it->kind == CAL) return MENU_CAL;
		return change(it->kind, 1) ? MENU_SETTING : MENU_NONE;
	case MENU_BACK: return MENU_CLOSE;
	}
	return MENU_NONE;
}

enum scene menu_scene(void) { return picked; }

/* A part of the time, or -- while it is unknown */
static void number(char *v, bool set, int digits, int x)
{
	if (set) snprintf(v, 16, "%0*d", digits, x);
	else snprintf(v, 16, "--");
}

void menu_draw(struct scope_dl *dl)
{
	static char val[N_ITEMS][16];
	struct scope_menu_line lines[N_ITEMS];
	struct scope_time t;

	clock_now(&t);
	for (int i = 0; i < N_ITEMS; i++) {
		char *v = val[i];
		bool edit = true;

		switch (items[i].kind) {
		case HOUR: number(v, t.set, 2, t.hour); break;
		case MINUTE: number(v, t.set, 2, t.min); break;
		case DAY: number(v, t.set, 1, t.day); break;
		case MONTH: number(v, t.set, 1, t.month); break;
		case YEAR: number(v, t.set, 1, t.year); break;
		case H12: snprintf(v, 16, "%s", settings.h12 ? "ON" : "OFF"); break;
		case DRIFT: snprintf(v, 16, "%s", settings.drift ? "ON" : "OFF"); break;
		case SCREEN: snprintf(v, 16, "%s", settings.round ? "TUBE" : "SCOPE"); break;
		case SIDCHIP: snprintf(v, 16, "%s", settings.sid_auto ? "AUTO" : settings.sid8580 ? "8580" : "6581"); break;
		case WIFI: snprintf(v, 16, "%s", timesync_state()); edit = false; break;
		default: v[0] = 0; edit = false; break;
		}
		lines[i] = (struct scope_menu_line){items[i].label, v, edit};
	}
	scope_menu_draw(dl, "MENU", lines, N_ITEMS, sel, &top, "A SELECT   B BACK");
}
