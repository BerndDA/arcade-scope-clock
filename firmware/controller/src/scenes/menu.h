/*
 * The menu on the scope: a clock face, a game, SID TUNES, the web radio and the other scenes;
 * SETTINGS, a second page: the tube's brightness (NO I2C without a tube board that has it), the SID chip, the test pattern, the circle generator's calibration,
 * the burn-in drift, the screen, the Wi-Fi state. Up/down choose a line,
 * left/right change a value, OK picks (on a value it steps forward, so one button does it all;
 * on SETTINGS it opens that page), BACK goes back from SETTINGS, or closes.
 * A scene can have a page of its own, which comes first; Menu again leads to the clock's.
 * From the pad and the serial keys now, the encoder later (main.c).
 */
#pragma once

#include "scope.h"

/* Stored in the settings by number: new ones go last */
enum scene { SCENE_TEST, SCENE_DIGITAL, SCENE_ANALOG, SCENE_CORE_GUARD, SCENE_RUNNER, SCENE_RING_DIVER, SCENE_TUNES,
             SCENE_RADIO, SCENE_COMICS, SCENE_KIWI, SCENE_VIDEO, SCENE_GIANA, SCENE_TRAILER, SCENE_BUBBLE, SCENE_VECTREX, SCENE_GAMEBOY, SCENE_FROGGER, SCENE_BOULDER, SCENE_THRUST, SCENE_SNES, SCENE_MOD, SCENE_CRAZY, SCENE_COUNT };   /* new ones at the end: notes.h keeps the number */
extern const char *const scene_names[SCENE_COUNT];

enum menu_key { MENU_UP, MENU_DOWN, MENU_LEFT, MENU_RIGHT, MENU_OK, MENU_BACK };
enum menu_action {
	MENU_NONE,
	MENU_CLOSE,     /* back to the picture */
	MENU_SCENE,     /* show menu_scene() (and close) */
	MENU_SETTING,   /* a setting changed: save when the menu closes */
	MENU_CAL,       /* CALIBRATE: the circle generator's calibration picture (and close) */
	MENU_GAME,      /* SNES, WOLFENSTEIN, JACK IN THE DARK: restart into menu_game(); the boot loader fetches it from the server if another is in the flash */
	MENU_DOOM,      /* DOOM: the boot loader fetches it from the server */
};

/* A scene's own menu: its values, which it keeps itself, and below them a few lines of help */
struct menu_app {
	const char *title;
	int n;                          /* lines with a value; 0: only help */
	const char *const *labels;
	const char *(*value)(int i);
	void (*change)(int i, int dir); /* one step */
	void (*opened)(void);           /* NULL: nothing to do */
	const char *const *help;        /* up to a NULL; NULL: none */
};
/* When the menu opens: on the scene's own page, or without one (NULL) on the first of the clock's */
void menu_reset(const struct menu_app *app);
bool menu_own(void);     /* the scene's own page is open */
bool menu_main(void);    /* from the scene's own page to the clock's first; false: it was there already */
enum menu_action menu_key(enum menu_key k);
enum scene menu_scene(void);
unsigned menu_game(void);               /* BOOT_KART, ... */
/* main.c: BOOT_KART (firmware/kart), BOOT_FZERO (firmware/fzero), BOOT_MWORLD (firmware/marioworld), BOOT_WOLF (firmware/wolfenstein) or BOOT_JACK (firmware/jack) */
bool app_game_here(unsigned game);      /* in the flash: it starts at once */
bool app_game_there(unsigned game);     /* in the flash, or on the server, if that answers */
bool app_game_may(unsigned game);       /* or perhaps on the server: its list isn't here yet */
bool app_game_waits(unsigned game);     /* chosen, but the list or what its cartridge keeps is still on its way */
void menu_draw(struct scope_dl *dl);
/* The page as it is drawn, for the pad's card: its title, its lines (at most MENU_LINES_MAX;
 * the values stay valid until the next call) and the chosen one; returns the number of lines */
#define MENU_LINES_MAX 24
int menu_lines(const char **title, struct scope_menu_line *lines, int *sel);
