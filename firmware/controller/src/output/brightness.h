/*
 * The tube's brightness: an MCP4725 (12-bit DAC) at the tube board's cathode, over I2C1 on GP14/GP15 (J3) through an
 * isolator. One level for the whole picture; the trimmer RV1 on the board stays the hard maximum.
 * The setting lives in the DAC itself, not in settings.h: its register holds the level while the tube board has power
 * (Kart, Doom and the others don't touch it), its EEPROM brings it back at the next start.
 * Without a tube board nothing answers: brightness_there() is false, the menu shows NO I2C, nothing is written.
 * From core 0's main loop only.
 */
#pragma once

#include <stdbool.h>

#define BRIGHTNESS_MAX 10            /* the levels: 1 (just visible) to this */
#define BRIGHTNESS_CODE_DARK 3560    /* the DAC's code for level 1: from here on up the grid stays at its dimmest */

/* Looks for the DAC and reads what it holds (under 1 ms): at the start and whenever the menu opens, as the tube board
 * has a supply of its own and may come later */
bool brightness_look(void);
bool brightness_there(void);         /* as brightness_look found it */
int brightness_level(void);          /* 1..BRIGHTNESS_MAX, the nearest to what the DAC holds */
bool brightness_set(int level);      /* seen at once; not in the EEPROM yet. False: nothing written */
void brightness_save(void);          /* into the EEPROM, if brightness_set changed it */
/* For measuring the tube's curve: the DAC's code itself (0 the brightest, 4095), never saved */
int brightness_code(void);
bool brightness_raw(int code);
