/* What the game in our console shows now, as strokes (simulator/tools/mario-kart's smklines.c, smkmenus.c). No platform code */
#pragma once
#include "console.h"
#include "smklines.h"

/* After each con_frame, drawn or not: which scene, whether the race's camera has moved, the game's letters */
void scene_frame(struct console *c);
/* The strokes; wide: a scope's 10 x 8 cm, else the round tube */
int scene_draw(struct console *c, bool wide, struct smk_shape *out, int max);
bool scene_race(void);   /* it is a race now, seen by its camera */
bool scene_waits(void);  /* the kart of the loading drives by, what comes next isn't seen yet: no buttons */
