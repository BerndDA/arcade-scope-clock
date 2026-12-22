/*
 * VECTREX: the Vectrex on the clock (firmware/common/vectrex, after Vectrex_EMU). The BIOS and the cartridges
 * aren't here: make vectrex puts them into the flash, from your own files (build/vectrex/). Without a
 * cartridge the BIOS plays Mine Storm. The beam's lines go to the display list as they are drawn, the sound
 * (the AY and the DAC) to the SID as samples, as the radio's.
 */
#pragma once

#include <stdbool.h>

#include "mode.h"

/* The files (store.h): "bios/vectrex" (8 KB, with Mine Storm in it) and the cartridges, "vectrex/..." */
bool vectrex_there(void);
/* The cartridge chosen in the menu: its name, and the next or the one before (dir) */
const char *vectrex_cart_name(void);
void vectrex_cart_step(int dir);
/* The cartridges in the flash (0: the BIOS alone, Mine Storm): how many, one's name, choose one */
int vectrex_cart_count(void);
const char *vectrex_cart_name_at(int i);
void vectrex_cart_set(int i);
/* Power on with the chosen cartridge; as a demo silent until a button. The pad: the d-pad is the stick,
   SELECT, VOLUME, B and A the buttons 1 to 4; the keys: left/right the stick, space button 4 */
extern const struct mode vectrex_mode;
