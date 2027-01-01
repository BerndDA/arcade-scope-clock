/*
 * Modes: the games, COMICS and VIDEO, behind one interface, so the main loop needs to know only the
 * table in mode.c. Only one runs at a time, so their variables share the same RAM (link/modes.incl): each part of it
 * gets its initial values when its mode is entered, and is another's afterwards. What has to outlast that (settings,
 * the chosen zoom) belongs into the scene's own file, which isn't in there. Some that aren't modes have a part, too:
 * SID TUNES, the radio, VICE's writes; none of them runs beside a mode or another of them.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game.h"
#include "menu.h"
#include "pad.h"
#include "scope.h"

/* The parts of the shared RAM, as in link/modes.incl */
enum mode_part {
	MODE_C64 = 1, MODE_SPRITES = 2, MODE_GIANA = 4, MODE_BUBBLE = 8, MODE_FROGGER = 0x10, MODE_BOULDER = 0x20,
	MODE_VECTREX = 0x40, MODE_GAMEBOY = 0x80, MODE_VIDEO = 0x100, MODE_RADIO = 0x200, MODE_VICE = 0x400,
	MODE_TUNES = 0x1000, MODE_RUNNER = 0x2000, MODE_RING_DIVER = 0x4000, MODE_CORE_GUARD = 0x8000,
	MODE_SPC = 0x10000, MODE_REMOTE = 0x20000, MODE_REMOTE_BUF = 0x40000,
	MODE_MOD = 0x80000, MODE_CRAZY = 0x100000,
};

/* A variable in a part of it, starting as 0: static uint8_t buf[1000] MODE_VAR(video); */
#ifndef MODE_VAR   /* (test/snes_test.c) */
#define MODE_VAR(part) __attribute__((section(".bss.mode_" #part), aligned(8)))
#endif

struct mode {
	unsigned parts;                       /* its parts of the shared RAM */
	bool (*there)(void);                  /* its game is on the server; NULL: nothing needed */
	void (*enter)(bool attract);          /* attract: silent, it plays itself. Its variables are fresh */
	void (*leave)(void);
	void (*update)(bool paused, struct scope_input in, struct pad_state pad);   /* every 20 ms; paused: behind the menu */
	void (*draw)(struct scope_dl *dl);
	bool (*sid)(uint8_t reg, uint8_t val, uint32_t cycle);   /* the C64's SID writes: true if this one was its own; NULL: no C64 */
	const char *(*stats)(void);           /* since the last call, for the log; "": nothing to say. NULL: never */
	const struct menu_app *menu;          /* its own menu, before the clock's; NULL: none */
};

/* The scene's mode; NULL: it isn't one */
const struct mode *mode_of(enum scene s);
void mode_enter(enum scene s, bool attract);
void mode_leave(void);
/* The one that runs, NULL: none */
const struct mode *mode_now(void);
bool mode_there(enum scene s);            /* false: a mode without its game */
/* These parts of the shared RAM with their initial values, for the ones that aren't modes. Whoever had it must have
   stopped */
void mode_ram(unsigned parts);
/* The rest of it, behind the highest of these parts */
void *mode_ram_rest(unsigned parts, size_t *size);
/* For a mode that waits for its file: n bytes, 8-byte aligned, that aren't the file's place (at, size): behind its parts if they fit there, else
   among them. NULL: nowhere. Afterwards mode_ram_again() sets up anew what was used of the parts */
uint8_t *mode_ram_spare(const uint8_t *at, uint32_t size, uint32_t n);
void mode_ram_again(uint8_t *from, uint32_t n);
uint8_t *mode_ram_list(void);             /* where MODE_REMOTE begins: between MODE_REMOTE_BUF and that there is nothing */
