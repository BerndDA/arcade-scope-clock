/*
 * VECTREX: the Vectrex on the clock (firmware/common/vectrex, after Vectrex_EMU). The BIOS and the cartridges
 * aren't here: your own files (server/vectrex/), from the server (system/roms.h; the menu's choice is there, too). Without a
 * cartridge the BIOS plays Mine Storm. The beam's lines go to the display list as they are drawn, the sound
 * (the AY and the DAC) to the SID as samples, as the radio's.
 */
#pragma once

#include "mode.h"

/* Power on with the chosen cartridge; as a demo silent until a button. The pad: the d-pad is the stick,
   SELECT, VOLUME, B and A the buttons 1 to 4; the keys: left/right the stick, space button 4 */
extern const struct mode vectrex_mode;
