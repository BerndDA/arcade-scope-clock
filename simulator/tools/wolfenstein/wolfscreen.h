/*
 * Everything but the level's view as strokes: title, menus, messages, a level's end. The engine draws them with a few
 * functions; built with ours in their place, which note what is on the screen (texts, pictures, frames) and then call
 * its own. GPL-2.0, as Intenseflow.
 */
#pragma once

#include "wolflines.h"

/* A level's frame has been drawn: whatever was on the screen is gone */
void wolfscreen_level(void);
/* What is on the screen, at most max shapes. 0: it is black; -1: no strokes for it (the story at an
   episode's end); -2: still a level's last frame */
int wolfscreen_shapes(doomlines_shape_t *out, int max);
