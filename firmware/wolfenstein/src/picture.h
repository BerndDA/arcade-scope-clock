/* What Wolfenstein shows, on the beam: picture.c. GPL-2.0, as Intenseflow */
#pragma once

#include <stdbool.h>

int picture_frame(bool level);          /* its strokes, or below 0: nothing new, the last one stays */
void picture_text(const char *line1, const char *line2);
void picture_detail(void);              /* the next detail, its number on the picture for a moment */
int picture_orbits(void);               /* the last frame's */
int picture_crowded(void);              /* frames made darker to fit, since the last call */
void picture_print(void);
