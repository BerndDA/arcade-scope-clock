/* WEB RADIO's, MOD TUNES' and GAME BOY's own menus: the SIDKick's LED, a value for each. In the first two it is its
 * DAC that plays, in GAME BOY the SID. Kept in the notes (notes.h). All other scenes leave it on */
#pragma once

#include "menu.h"

extern const struct menu_app radio_menu, mod_menu, gameboy_menu;

enum dac_scene { DAC_RADIO, DAC_MOD, DAC_GAMEBOY, DAC_SCENES };
bool dac_led_on(enum dac_scene s);
void dac_led(enum dac_scene s, bool on);    /* seen at once if that scene is on */
