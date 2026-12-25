/* What Super Mario World's picture is drawn with: lines and ellipses in the SNES' pixels, clipped to the picture and
 * cut by what is in front of them; and strokes from pixels. smwdraw.c, for smwlines.c and smwmenus.c */
#pragma once

#include "smwlines.h"

#define SMW_U (1.3f / 128.0f)      /* picture units a pixel: the SNES' 256 fill the width */
#define SMW_MID 122.0f             /* the line in the picture's middle: 20 to 224 on a scope */

/* Used most; the Pico keeps them in its RAM */
#ifndef SMW_HOT
#define SMW_HOT
#endif

void smw_begin(bool wide, struct smw_shape *out, int max);
int smw_count(void);
void smw_limit(int max);                                                   /* no more shapes than so many, from now on */
void smw_clip(float x0, float y0, float x1, float y1);                     /* only in there, from now on */
void smw_line(float x1, float y1, float x2, float y2, int part);          /* pixels, y down */
void smw_arc(float x, float y, float rx, float ry, uint8_t mask, int part);
#define SMW_TOP 0x0F
#define SMW_BOTTOM 0xF0
void smw_hide(float x0, float y0, float x1, float y1);                    /* nothing drawn later shows in there */
void smw_text(const char *s, float x, float y, float h, int part);        /* centred; h: a letter's height, pixels */
void smw_text_l(const char *s, float x, float y, float h, int part);      /* from its left edge */
float smw_text_w(const char *s, float h);

/* Strokes from pixels: thin lines followed, straightened. Bits: a row is `words` words, bit 0 the leftmost pixel */
#define SMW_BITS_W 512
/* What a trace works with; two at once on two cores need one each. `stop` set from outside: it ends soon, with nothing */
struct smw_dot { int16_t x, y; };
struct smw_tracer {
	struct smw_dot *path; int most;                                   /* the longest line it follows in one go, pixels */
	volatile bool stop;
	uint32_t *b; int w, h;                                            /* its own, from here on */
	uint32_t was[5][SMW_BITS_W / 32], gone[2][SMW_BITS_W / 32];
};
/* bits is used up. tol: how far a stroke may be from its pixels; least: shorter ones are left out (pixels) */
int smw_trace(struct smw_tracer *t, uint32_t *bits, int words, int h, float tol, int least, struct smw_seg *out, int max);
