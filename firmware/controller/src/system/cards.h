/* The cards for the pad's screen, see cards.c. Main loop only. */
#pragma once

#include <stdbool.h>

#include "menu.h"

void card_scene(enum scene s, bool attract);   /* attract: a game plays itself until A */
void card_menu(void);      /* every frame while the menu is open: only a change goes out */
void card_cal(void);       /* the calibration picture */
void card_letters(void);   /* @letters */
void card_strokes(void);   /* @strokes */
void card_tilted(void);
void card_fill(void);       /* the stick is filled */
void card_sidkick(void);    /* @tilt */
void card_spirals(void);   /* @spiral */
