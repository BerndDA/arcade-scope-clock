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
	if (!bad) printf("menu_test: ok\n");
	return bad != 0;
}
