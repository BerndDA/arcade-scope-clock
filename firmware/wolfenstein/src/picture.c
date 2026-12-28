/*
 * Wolfenstein's strokes into the clock's display lists (../controller/src/output/beam.c shows them), straight in,
 * without a list of its own: as ../doom/src/picture.c, from which it comes. GPL-2.0, as Intenseflow.
 */
#include "picture.h"

#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "pico/time.h"
#include "scope.h"
#include "settings.h"

#include "doomlines.h"
#include "shapes.h"
#include "usbview.h"

#define BRIGHT 3.0f             /* the strokes' repeats, times the usual; the dim ones 1: as on the Mac (clock.c there) */
#define LEAST  0.5f
#define ORBITS 850              /* 1/35 s has 892 */
#define SHAPES 1000

static struct scope_dl *dl;
static int strokes, orbits, crowded;
static const struct scope_dl *last;

static void begin(void)
{
    dl = beam_frame_begin();
    usbview_reuse(dl);
    scope_dl_begin(dl, 0.0f, 0.0f);
    scope_dl_round(dl, shapes_is_wide() ? 0.0f : SCOPE_TUBE_R);
    if (settings.round) scope_dl_gain(dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);
    else scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);     /* a scope: its 10 cm are the output's +-1, its 8 cm +-0.8 */
    strokes = 0;
}

/* For wolflines.cpp. An item's every: 0 a dim one, else its light in 16ths, until fit() is done */
void picture_put(int kind, int mask, int part, float a, float b, float c, float d)
{
    const int n = dl->n;

    strokes++;
    dl->bright = part == DOOMLINES_DIM ? 1.0f : BRIGHT * (float)doomlines_light / 16.0f;
    if (kind == DOOMLINES_LINE) scope_line(dl, a, b, c, d);
    else if (c > 0.0f && d > 0.0f) scope_ellipse(dl, a, b, c, d, (uint8_t)mask);
    for (int i = n; i < dl->n; i++) dl->items[i].every = part == DOOMLINES_DIM ? 0 : doomlines_light;
}

/* Full of strokes: the bright ones a little darker, until the frame fits into 1/35 s */
static void fit(void)
{
    orbits = scope_dl_orbits(dl);
    if (orbits > ORBITS) crowded++;
    for (float bright = BRIGHT - 0.125f; orbits > ORBITS && bright >= LEAST; bright -= 0.125f) {
        orbits = 0;
        for (int i = 0; i < dl->n; i++) {
            struct scope_orbit *o = &dl->items[i];

            if (o->every) {
                const float r = o->path_len / SCOPE_LREF * bright * (float)o->every / 16.0f + 0.5f;

                o->orbits = (uint8_t)(r < 1.0f ? 1.0f : r > 16.0f ? 16.0f : r);
            }
            orbits += o->orbits;
        }
    }
    for (int i = 0; i < dl->n; i++) dl->items[i].every = dl->items[i].every > 0;     /* for the output: 1, on each pass */
}

static uint32_t told;           /* until then the detail's number is shown, ms; 0: not */
void picture_detail(void)
{
    shapes_detail(true);
    told = (to_ms_since_boot(get_absolute_time()) + 1500) | 1u;
}
static void tell(void)
{
    char s[] = "DETAIL 1";
    const int n = dl->n;

    if (told && (int32_t)(told - to_ms_since_boot(get_absolute_time())) <= 0) told = 0;
    if (!told) return;
    s[7] = (char)('1' + shapes_detail(false));
    dl->bright = 1.0f;
    scope_text(dl, s, 0.0f, 0.85f, 0.09f);
    for (int i = n; i < dl->n; i++) dl->items[i].every = 0;     /* as the dim ones: fit() leaves them */
}

int picture_frame(bool level)
{
    begin();
    const int shown = shapes(level, SHAPES);

    if (shown < 0) return shown;                /* the list isn't published: the last one stays */
    if (level) tell();
    fit();
    if (settings_edge()) scope_edge_mark(dl, settings.round);
    beam_frame_publish(dl);
    usbview_frame(dl, shapes_is_wide());
    last = dl;
    return strokes;
}

void picture_text(const char *line1, const char *line2)
{
    begin();
    dl->bright = 1.0f;
    scope_text(dl, line1, 0.0f, 0.1f, 0.14f);
    /* what is long in lines of 28 */
    for (float y = -0.15f; *line2 && y > -0.9f; y -= 0.14f) {
        char s[29];
        size_t n = strlen(line2);

        if (n > 28) { n = 28; while (n > 1 && line2[n] != ' ') n--; if (n == 1) n = 28; }
        memcpy(s, line2, n);
        s[n] = 0;
        scope_text(dl, s, 0.0f, y, 0.075f);
        line2 += n;
        while (*line2 == ' ') line2++;
    }
    beam_frame_publish(dl);
    last = dl;
}

int picture_orbits(void) { return orbits; }
int picture_crowded(void) { const int n = crowded; crowded = 0; return n; }

/* The list being shown, as text: for tools/shot.js */
void picture_print(void)
{
    if (!last) return;
    printf("picture %d %d %d\n", last->n, last->dropped, scope_dl_orbits(last));
    for (int i = 0; i < last->n; i++) {
        const struct scope_orbit *o = &last->items[i];
        float cx, cy, rx, ry;

        scope_orbit_shape(last, o, &cx, &cy, &rx, &ry);
        printf("%d %d %d %d %d %d %d %d\n", (int)(cx * 1e4f), (int)(cy * 1e4f), (int)(rx * 1e4f), (int)(ry * 1e4f), SCOPE_MUX_SEL(o->mux), o->mask, o->orbits, o->every);
    }
    printf("end\n");
}
