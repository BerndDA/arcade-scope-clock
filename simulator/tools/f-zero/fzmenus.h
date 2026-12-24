/* F-Zero's picture, whatever the game shows: a race (fzlines.c) with the words over it, or one of the other screens,
 * drawn anew. All from the console's RAM, the words from the copy of the sprites' table in it. Plain C, float */
#pragma once

#include "fzlines.h"

bool fz_racing(const uint8_t *ram);      /* a race with its camera: needs the track */
bool fz_course(const uint8_t *ram);      /* a course's name before it: shows its map */
/* t: the track, if fz_racing or fz_course. frame: counts on, for what turns */
int fz_picture(const struct fz_track *t, const uint8_t *ram, const uint16_t *color, unsigned frame, bool wide, struct fz_shape *out, int max);
