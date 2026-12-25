/* What the game in our console shows now, as strokes (simulator/tools/mario-world). No platform code */
#pragma once
#include "console.h"
#include "smwlines.h"

/* The strokes; wide: a scope's 10 x 8 cm, else the round tube */
int scene_draw(struct console *c, bool wide, struct smw_shape *out, int max);
bool scene_level(const struct console *c);  /* one plays */

/* ../kart/src/picture.c draws these, too: by its names */
#define smk_shape  smw_shape
#define SMK_SHAPES SMW_SHAPES
#define SMK_BACK   SMW_BACK
#define SMK_LINE   SMW_LINE
