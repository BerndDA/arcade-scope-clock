/* Super Mario World's words over a level, and all other screens */
#pragma once

#include "smwlines.h"

void smw_menus(const struct smw_src *src, int mode);   /* mode: the game's ($0100) */
/* A message box is open: drawn, and nothing drawn later shows in it */
bool smw_message(const struct smw_src *src);
