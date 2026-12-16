/*
 * The menu on the scope: a clock face, a game, SID TUNES, the web radio or the test pattern; the time
 * and date by hand; the digital face's 12 hours; the burn-in drift; the
 * Wi-Fi state; the circle generator's calibration. Up/down choose a line, left/right change a value, OK picks
 * (on a value it steps forward, so one button does it all), BACK closes.
 * From the pad and the serial keys now, the encoder later (main.c).
 */
#pragma once

#include "scope.h"

/* Stored in the settings by number: new ones go last */
enum scene { SCENE_TEST, SCENE_DIGITAL, SCENE_ANALOG, SCENE_CORE_GUARD, SCENE_RUNNER, SCENE_RING_DIVER, SCENE_TUNES,
             SCENE_RADIO, SCENE_COMICS, SCENE_KIWI, SCENE_VIDEO, SCENE_GIANA, SCENE_TRAILER, SCENE_BUBBLE, SCENE_COUNT };   /* new ones at the end: settings.scene keeps the number */
extern const char *const scene_names[SCENE_COUNT];

enum menu_key { MENU_UP, MENU_DOWN, MENU_LEFT, MENU_RIGHT, MENU_OK, MENU_BACK };
enum menu_action {
	MENU_NONE,
	MENU_CLOSE,     /* back to the picture */
	MENU_SCENE,     /* show menu_scene() (and close) */
	MENU_SETTING,   /* a setting changed: save when the menu closes */
	MENU_CAL,       /* CALIBRATE: the circle generator's calibration picture (and close) */
};

enum menu_action menu_key(enum menu_key k);
enum scene menu_scene(void);
void menu_draw(struct scope_dl *dl);
