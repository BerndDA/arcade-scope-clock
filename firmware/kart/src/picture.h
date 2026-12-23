/* The game's picture on the beam: picture.c */
#pragma once

#include <stdbool.h>

#include "console.h"

extern bool picture_wide;               /* for a scope's 10 x 8 cm, else the round tube */
void picture_frame(struct console *c);  /* after con_frame and scene_frame */
void picture_text(const char *line1, const char *line2);
/* Since the last call: the most strokes and orbits, frames made darker to fit */
void picture_stats(int *strokes, int *orbits, int *darker);
void picture_print(void);               /* the list being shown, as text: ../doom/tools/shot.js */
