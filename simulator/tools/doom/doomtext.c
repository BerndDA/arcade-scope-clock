/* Text in the clock's own stroke font, from the one copy there is (firmware/common/scope/dlist.c, MIT): its glyphs are
   private to that file, so it is included here. GPL-2.0-or-later. */
#include "dlist.c"

#include "doomlines.h"

static const struct glyph *glyph_of(char c) { return find_plain(to_upper((uint8_t)c)); }

float doomlines_text_width(const char *s, float h)
{
    float w = -0.5f;

    for (; *s; s++) w += (*s == ' ' || !glyph_of(*s) ? 0.6f : glyph_of(*s)->w) + 0.5f;
    return w * h / 2.0f;
}

void doomlines_text(const char *s, float x, float y, float h, int part)
{
    const float k = h / 2.0f;

    for (; *s; s++) {
        const struct glyph *g = glyph_of(*s);

        for (int i = 0; g && i < g->n; i++) {
            const struct glyph_op *o = &g->ops[i];

            if (o->t == 'L') doomlines_put(DOOMLINES_LINE, 0xff, part, x + o->a * k, y + o->b * k, x + o->c * k, y + o->d * k);
            else doomlines_put(DOOMLINES_ELLIPSE, o->mask, part, x + o->a * k, y + o->b * k, o->c * k, o->d * k);
        }
        x += ((g ? g->w : 0.6f) + 0.5f) * k;
    }
}

int doomlines_letter(char c, float v[][4], int max, float *w)
{
    const struct glyph *g = glyph_of(c);
    int n = 0;

    *w = g ? g->w : 0.6f;
    for (int i = 0; g && i < g->n; i++) {
        const struct glyph_op *o = &g->ops[i];

        if (o->t == 'L') {
            if (n < max) { v[n][0] = o->a; v[n][1] = o->b; v[n][2] = o->c; v[n][3] = o->d; n++; }
            continue;
        }
        for (int k = 0; k < 8; k++) {                           /* octant 0 from the leftmost point, clockwise */
            const float p = (float)k * 0.78539816f, q = p + 0.78539816f;

            if (!(o->mask >> k & 1) || n == max) continue;
            v[n][0] = o->a - o->c * cosf(p); v[n][1] = o->b + o->d * sinf(p);
            v[n][2] = o->a - o->c * cosf(q); v[n][3] = o->b + o->d * sinf(q);
            n++;
        }
    }
    return n;
}
