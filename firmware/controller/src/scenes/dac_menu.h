/* WEB RADIO's and MOD TUNES' own menus: the SIDKick's LED while its DAC plays, a value for each. Kept in the notes
 * (notes.h). The other scenes with samples (VIDEO, VECTREX) leave it on */
#pragma once

#include "menu.h"

extern const struct menu_app radio_menu, mod_menu;

enum dac_scene { DAC_RADIO, DAC_MOD };
bool dac_led_on(enum dac_scene s);
void dac_led(enum dac_scene s, bool on);    /* seen at once if that scene is on */
