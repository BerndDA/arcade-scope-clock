/* See shapes.h. GPL-2.0, as Intenseflow */
#include "wl_def.h"
#undef abs

#include "wolfscreen.h"
#include "shapes.h"

int shapes(bool level, int max) { return level ? wolflines_shapes(NULL, max) : wolfscreen_shapes(NULL, max); }
void shapes_wide(bool scope) { doomlines_wide = scope; }
bool shapes_is_wide(void) { return doomlines_wide; }
const int *shapes_most(void) { return wolflines_most; }
/* The next weapon, for which the engine has a button, but no key */
void shapes_buttons(void) { buttonscan[bt_nextweapon] = SDLK_PAGEUP; }
