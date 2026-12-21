/*
 * VECTREX: the Vectrex on the clock (firmware/common/vectrex, after Vectrex_EMU). The BIOS and the cartridges
 * aren't here: make vectrex puts them into the flash, from your own files (build/vectrex/). Without a
 * cartridge the BIOS plays Mine Storm. The beam's lines go to the display list as they are drawn, the sound
 * (the AY and the DAC) to the SID as samples, as the radio's.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "pad.h"
#include "scope.h"

/* Where make vectrex puts them: 252 KB below BUBBLE BOBBLE. So the firmware must end below it (make build checks) */
#define VECTREX_OFFSET (0x150000u)
#define VECTREX_SIZE (0x3F000u)

/* The store (tools/vectrex_pack.py writes it): this header, then the BIOS and the cartridges */
#define VECTREX_MAGIC "VECTREX1"
#define VECTREX_CARTS_MAX 31
struct vectrex_store {
	char magic[8];
	uint32_t count;               /* entries: the first is the BIOS alone (Mine Storm) */
	uint32_t bios;                /* its offset from the store's start; 8 KB */
	struct {
		char name[24];            /* for the menu, upper case, 0-terminated */
		uint32_t offset, size;    /* size 0: no cartridge */
	} cart[VECTREX_CARTS_MAX];
};

bool vectrex_there(void);
/* The cartridge chosen in the menu: its name, and the next or the one before (dir) */
const char *vectrex_cart_name(void);
void vectrex_cart_step(int dir);
/* The cartridges in the flash (0: the BIOS alone, Mine Storm): how many, one's name, choose one */
int vectrex_cart_count(void);
const char *vectrex_cart_name_at(int i);
void vectrex_cart_set(int i);
/* Power on with the chosen cartridge. attract: silent until a button. The C64 emulator's RAM is the
   Vectrex's until vectrex_leave() */
void vectrex_enter(bool attract);
void vectrex_leave(void);
/* Every frame (50 Hz, a Vectrex frame). paused: behind the menu, silent. The pad: the d-pad is the stick,
   SELECT, VOLUME, B and A the buttons 1 to 4; the keys: left/right the stick, space button 4 */
void vectrex_update(bool paused, struct scope_input in, struct pad_state pad);
void vectrex_draw(struct scope_dl *dl);
/* Since the last call, for the log */
const char *vectrex_stats(void);
