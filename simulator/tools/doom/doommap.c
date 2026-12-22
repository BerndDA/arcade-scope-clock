/*
 * Doom's automap as strokes, see doomlines.h. Where it looks (follow, pan, zoom), the marks and the cheat are private to
 * am_map.c, so that file is compiled here, unchanged, in place of its own: all its keys work. GPL-2.0-or-later, as Doom.
 */
#include "am_map.c"

#include <math.h>

#include "doomlines.h"

extern char *mapnames[];

#define EDGE   1.28f            /* the round screen */
#define FOOT   (doomlines_wide ? -0.88f : -0.98f)       /* below: the level's name */
#define HIGH   (DOOMLINES_HIGH - 0.02f)                 /* a scope's upper edge */

static float mid_x, mid_y, per_unit;
static float ring[32][2];               /* the key doors' letters: no line runs through them */
static int rings;
#define RING 0.062f

static float map_x(fixed_t x) { return ((float)x / 65536.0f - mid_x) * per_unit; }
static float map_y(fixed_t y) { return ((float)y / 65536.0f - mid_y) * per_unit; }

static int inside(float x, float y)     /* with room for a letter */
{
    return y > FOOT + 0.06f && (doomlines_wide ? fabsf(x) < EDGE - 0.08f && y < HIGH - 0.08f : hypotf(x, y) < EDGE - 0.08f);
}

/* What of a line lies outside the rings from the k-th on */
static void around(float x1, float y1, float x2, float y2, int part, int k)
{
    for (; k < rings; k++) {
        const float px = x1 - ring[k][0], py = y1 - ring[k][1], dx = x2 - x1, dy = y2 - y1;
        const float a = dx * dx + dy * dy, b = px * dx + py * dy, d = b * b - a * (px * px + py * py - RING * RING);

        if (a <= 0.0f || d <= 0.0f) continue;
        const float from = (-b - sqrtf(d)) / a, to = (-b + sqrtf(d)) / a;
        if (to <= 0.0f || from >= 1.0f) continue;
        if (from > 0.0f) around(x1, y1, x1 + dx * from, y1 + dy * from, part, k + 1);
        if (to < 1.0f) around(x1 + dx * to, y1 + dy * to, x2, y2, part, k + 1);
        return;
    }
    doomlines_put(DOOMLINES_LINE, 0xff, part, x1, y1, x2, y2);
}

/* What of from to to, along a line that starts at p and goes on by d, lies above the limit */
static void above(float p, float d, float limit, float *from, float *to)
{
    if (fabsf(d) < 1e-6f) { if (p < limit) *to = *from; return; }
    const float at = (limit - p) / d;

    if (d > 0.0f) *from = fmaxf(*from, at); else *to = fminf(*to, at);
}

/* A line within the screen and above its foot; those shorter than least not at all */
static void draw(float x1, float y1, float x2, float y2, int part, float least)
{
    const float dx = x2 - x1, dy = y2 - y1, a = dx * dx + dy * dy, b = x1 * dx + y1 * dy, d = b * b - a * (x1 * x1 + y1 * y1 - EDGE * EDGE);
    float from = 0.0f, to = 1.0f;

    if (a < least * least || a <= 0.0f) return;
    if (doomlines_wide) {
        above(x1, dx, -EDGE, &from, &to);
        above(-x1, -dx, -EDGE, &from, &to);
        above(-y1, -dy, -HIGH, &from, &to);
    } else {
        if (d <= 0.0f) return;
        from = fmaxf(0.0f, (-b - sqrtf(d)) / a);
        to = fminf(1.0f, (-b + sqrtf(d)) / a);
    }
    above(y1, dy, FOOT, &from, &to);
    if (to <= from) return;
    around(x1 + dx * from, y1 + dy * from, x1 + dx * to, y1 + dy * to, part, part == DOOMLINES_OWN ? rings : 0);
}

/* As AM_drawWalls tells them apart: walls bright, steps in the floor or ceiling dim. -1: not on the map */
static int kind(const line_t *l)
{
    if (!cheating && !(l->flags & ML_MAPPED)) return plr->powers[pw_allmap] && !(l->flags & LINE_NEVERSEE) ? DOOMLINES_DIM : -1;
    if ((l->flags & LINE_NEVERSEE) && !cheating) return -1;
    if (!l->backsector || (l->flags & ML_SECRET) || l->special == 39 || doomlines_key(l->special)) return DOOMLINES_WALLS;
    return l->backsector->floorheight != l->frontsector->floorheight || l->backsector->ceilingheight != l->frontsector->ceilingheight ? DOOMLINES_DIM : -1;
}

/* The player's arrow (Doom's), or a triangle for a thing: size map units from the middle to its tip */
static void figure(const mline_t *l, int n, float unit, float size, const mobj_t *m, int part)
{
    const float a = (float)m->angle / 4294967296.0f * 6.2831853f, c = cosf(a), s = sinf(a), k = fmaxf(size * per_unit, m == plr->mo ? 0.07f : 0.03f) / unit;
    const float x = map_x(m->x), y = map_y(m->y);

    for (; n--; l++) {
        const float x1 = (float)l->a.x * k, y1 = (float)l->a.y * k, x2 = (float)l->b.x * k, y2 = (float)l->b.y * k;

        draw(x + x1 * c - y1 * s, y + x1 * s + y1 * c, x + x2 * c - y2 * s, y + x2 * s + y2 * c, part, 0.0f);
    }
}

void doomlines_map(void)
{
    const char *name = gamemode == commercial ? "" : mapnames[(gameepisode - 1) * 9 + gamemap - 1];

    rings = 0;
    /* the width of Doom's map window fills the round screen; above and below there is more of the map */
    mid_x = ((float)m_x + (float)m_w / 2.0f) / 65536.0f;
    mid_y = ((float)m_y + (float)m_h / 2.0f) / 65536.0f;
    per_unit = 2.6f / ((float)m_w / 65536.0f);

    /* what matters most first, in case it gets too many */
    figure(player_arrow, arrlen(player_arrow), (float)((8 * PLAYERRADIUS) / 7), 18.0f, plr->mo, DOOMLINES_OWN);
    doomlines_text(name, -doomlines_text_width(name, 0.075f) / 2.0f, doomlines_wide ? -0.99f : -1.10f, 0.075f, DOOMLINES_OWN);
    for (int i = 0; i < AM_NUMMARKPOINTS; i++) {                /* the marks (M sets one, C clears them) */
        const float x = map_x(markpoints[i].x), y = map_y(markpoints[i].y);
        const char s[2] = { (char)('0' + i), 0 };

        if (markpoints[i].x != -1 && inside(x, y)) doomlines_text(s, x, y, 0.07f, DOOMLINES_OWN);
    }
    for (int i = 0; i < numlines && rings < 32; i++) {              /* the doors that need a key: its letter in a ring, one a door */
        const line_t *l = &lines[i];
        const char s[2] = { doomlines_key(l->special), 0 };
        const float x = (map_x(l->v1->x) + map_x(l->v2->x)) / 2.0f, y = (map_y(l->v1->y) + map_y(l->v2->y)) / 2.0f;
        int k = 0;

        if (!s[0] || kind(l) < 0 || !inside(x, y)) continue;
        while (k < rings && hypotf(x - ring[k][0], y - ring[k][1]) > 0.13f) k++;
        if (k < rings) continue;
        ring[rings][0] = x; ring[rings++][1] = y;
        doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, x, y, RING, RING);
        doomlines_text(s, x - doomlines_text_width(s, 0.065f) / 2.0f, y - 0.0325f, 0.065f, DOOMLINES_OWN);
    }
    for (int part = DOOMLINES_WALLS; part <= DOOMLINES_DIM; part++)
        for (int i = 0; i < numlines; i++) if (kind(&lines[i]) == part)
            draw(map_x(lines[i].v1->x), map_y(lines[i].v1->y), map_x(lines[i].v2->x), map_y(lines[i].v2->y), part, part == DOOMLINES_WALLS ? 0.008f : 0.02f);
    if (cheating == 2)
        for (int i = 0; i < numsectors; i++) for (const mobj_t *m = sectors[i].thinglist; m; m = m->snext)
            if (m != plr->mo) figure(thintriangle_guy, arrlen(thintriangle_guy), 65536.0f, 16.0f, m, DOOMLINES_DIM);
}
