/* What the game in our console shows now, as strokes (simulator/tools/f-zero's fzlines.c, fzmenus.c). No platform code */
#pragma once
#include "console.h"
#include "fzlines.h"

/* The strokes; wide: a scope's 10 x 8 cm, else the round tube */
int scene_draw(struct console *c, bool wide, struct fz_shape *out, int max);
bool scene_race(const struct console *c);   /* it is a race now, not its end: the pad drives */

/* ../kart/src/picture.c draws these, too: by its names */
#define smk_shape  fz_shape
#define SMK_SHAPES FZ_SHAPES
#define SMK_BACK   FZ_BACK
#define SMK_LINE   FZ_LINE
