/* The menu's SNES line: which games it offers, with a server and without (make check) */
#include <stdio.h>
#include <string.h>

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

static int bad;
static int own_values[2];
static const char *own_value(int i) { static char s[2][8]; snprintf(s[i], 8, "%d", own_values[i]); return s[i]; }
static void own_change(int i, int dir) { own_values[i] += dir; }
static void line(const char *value, bool arrows, const char *what)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	menu_lines(&title, l, &sel);
	if (strcmp(l[sel].label, "SNES") || strcmp(l[sel].value, value) || l[sel].edit != arrows) {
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
	/* a scene's own page: first, then the clock's, then closed; its values are its own */
	static const char *const labels[] = {"ONE", "TWO"};
	static const struct menu_app own = {"OWN", 2, labels, own_value, own_change};
	menu_reset(&own);
	if (!menu_own() || menu_lines(&title, l, &sel) != 2 || strcmp(title, "OWN") || strcmp(l[1].label, "TWO") || strcmp(l[1].value, "0")) { printf("not its own page\n"); bad++; }
	menu_key(MENU_DOWN);
	if (menu_key(MENU_OK) != MENU_NONE || menu_key(MENU_RIGHT) != MENU_NONE || menu_key(MENU_LEFT) != MENU_NONE || own_values[1] != 1 || own_values[0]) { printf("its values: %d %d\n", own_values[0], own_values[1]); bad++; }
	if (menu_key(MENU_BACK) != MENU_CLOSE) { printf("back doesn't close it\n"); bad++; }
	if (!menu_main() || menu_own() || (menu_lines(&title, l, &sel), strcmp(title, "MENU"))) { printf("not on to the clock's\n"); bad++; }
	if (menu_main()) { printf("the clock's leads to the clock's\n"); bad++; }
	menu_reset(NULL);
	if (menu_own() || menu_main() || menu_key(MENU_BACK) != MENU_CLOSE) { printf("without its own it is another menu\n"); bad++; }
	if (!bad) printf("menu_test: ok\n");
	return bad != 0;
}
