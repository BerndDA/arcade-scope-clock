/* What Doom shows, on the beam: picture.c. GPL-2.0-or-later */
#pragma once

int picture_frame(void);                /* its strokes, or -1: nothing to show */
void picture_text(const char *line1, const char *line2);
int picture_orbits(void);               /* the last frame's */
int picture_crowded(void);              /* frames made darker to fit, since the last call */
void picture_print(void);
