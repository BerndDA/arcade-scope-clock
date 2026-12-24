/* What fzlines.c and fzmenus.c draw with, between the two of them */
#pragma once

#include "fzlines.h"

void fz_begin(bool wide, struct fz_shape *out, int max);
int fz_count(void);                                              /* shapes so far */
void fz_line(float x1, float y1, float x2, float y2, int part);
void fz_ellipse(float cx, float cy, float rx, float ry, uint8_t mask, int part);   /* mask: eighths of a turn */
void fz_hide(float x0, float x1, float y0, float y1);
void fz_solid(int type, float cx, float cy, float unit, float rel, int part);
void fz_view(const struct fz_track *t, const struct fz_race *r, bool wide);        /* the race; what is hidden before stays so */
void fz_map(const struct fz_track *t, const struct fz_race *r, float low, float width, float room, int part);
