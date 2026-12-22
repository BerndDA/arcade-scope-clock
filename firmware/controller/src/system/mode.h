/*
 * Modes: the scenes that bring a machine of their own, behind one interface, so the main loop needs to know only the
 * table in mode.c. Only one runs at a time, so their variables share the same RAM (link/modes.incl): each part of it
 * gets its initial values when its mode is entered, and is another's afterwards. What has to outlast that (settings,
 * the chosen zoom) belongs into the scene's own file, which isn't in there.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "menu.h"
#include "pad.h"
#include "scope.h"

/* The parts of the shared RAM, as in link/modes.incl */
enum mode_part { MODE_SPRITES = 1, MODE_GIANA = 2, MODE_BUBBLE = 4, MODE_FROGGER = 8, MODE_BOULDER = 16 };

struct mode {
	unsigned parts;                       /* its parts of the shared RAM */
	bool (*there)(void);                  /* its game is in the flash */
	void (*enter)(bool attract);          /* attract: silent, it plays itself. Its variables are fresh */
	void (*leave)(void);
	void (*update)(bool paused, struct scope_input in, struct pad_state pad);   /* every 20 ms; paused: behind the menu */
	void (*draw)(struct scope_dl *dl);
	bool (*sid)(uint8_t reg, uint8_t val, uint32_t cycle);   /* the C64's SID writes: true if this one was its own */
	const char *(*stats)(void);           /* since the last call, for the log */
};

/* The scene's mode; NULL: it isn't one */
const struct mode *mode_of(enum scene s);
void mode_enter(enum scene s, bool attract);
void mode_leave(void);
/* The one that runs, NULL: none */
const struct mode *mode_now(void);
/* These parts of the shared RAM with their initial values, for a scene that isn't a mode yet (GAME BOY); it must not
   be one that runs beside a mode */
void mode_ram(unsigned parts);
