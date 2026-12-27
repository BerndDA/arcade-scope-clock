/* Title, menus and a level's end as strokes: wolfscreen.h. Float only. GPL-2.0, as Intenseflow */
#include <math.h>
#include <string.h>

#include "wl_def.h"
#undef abs

#include "wolfscreen.h"
#include "wolfart.h"

extern SDL_Color curpal[256];

/* ------------------------------------------------------------ what is there */

enum { TEXT, PICTURE, FRAME };
typedef struct { uint8_t kind, color; short chunk; float x, y, w, h; char s[44]; } item_t;     /* a frame's line: w or h 0 */
static item_t items[160];
static int n_items;
static bool story;              /* the pages at an episode's end */

static void take(int i) { items[i] = items[--n_items]; }

static item_t *add(int kind, float x, float y, float w, float h)
{
    if (n_items == (int)(sizeof items / sizeof items[0])) n_items--;
    item_t *t = &items[n_items++];
    *t = {};
    t->kind = (uint8_t)kind; t->x = x; t->y = y; t->w = w; t->h = h;
    return t;
}

/* Something is painted over this: gone is what lies (or has its middle) in it */
static void over(float x, float y, float w, float h, bool any)
{
    for (int i = n_items - 1; i >= 0; i--) {
        const item_t *t = &items[i];
        const float mx = t->x + t->w / 2.0f, my = t->y + t->h / 2.0f;
        const bool middle = mx >= x && mx <= x + w && my >= y && my <= y + h;

        if (middle || (any && t->kind != FRAME && t->x < x + w && t->x + t->w > x && t->y + 3.0f < y + h && t->y + t->h - 3.0f > y)) take(i);
    }
}

void wolfscreen_level(void) { n_items = 0; story = false; }

/* ----------------------------------------------- in place of the engine's */

void engine_VWB_DrawPropString(const char *s);
void VWB_DrawPropString(const char *s)
{
    const float x = (float)px, y = (float)py;
    word w, h;

    VW_MeasurePropString(s, &w, &h);
    engine_VWB_DrawPropString(s);
    if (!*s) return;
    if (*s == '\x80' && !s[1]) {                                /* the cursor where a name is typed: drawn again, it goes */
        for (int i = 0; i < n_items; i++) if (items[i].s[0] == '\x80') { take(i); return; }
    } else for (int i = n_items - 1; i >= 0; i--)
        if (items[i].kind == TEXT && items[i].s[0] != '\x80' && fabsf(items[i].x - x) < 1.0f && fabsf(items[i].y - y) < 1.0f) take(i);
    if (fontcolor == backcolor) return;                         /* (so the engine wipes a line out) */
    item_t *t = add(TEXT, x, y, (float)w, (float)h);
    t->color = fontcolor;
    for (size_t i = 0; i < sizeof t->s - 1 && s[i]; i++) t->s[i] = (uint8_t)s[i] > 128 && (uint8_t)s[i] < 139 ? (char)('0' + (uint8_t)s[i] - 129) : s[i];
}

static void picture(int chunk, float x, float y)
{
    const pictabletype *p = &pictable[chunk - STARTPICS];

    if (chunk == H_TOPWINDOWPIC) { n_items = 0; story = true; }
    over(x, y, (float)p->width, (float)p->height, false);
    add(PICTURE, x, y, (float)p->width, (float)p->height)->chunk = (short)chunk;
}

void engine_VWB_DrawPic(int x, int y, int chunk);
void VWB_DrawPic(int x, int y, int chunk) { engine_VWB_DrawPic(x, y, chunk); picture(chunk, (float)(x & ~7), (float)y); }

void engine_CA_CacheScreen(int chunk);
void CA_CacheScreen(int chunk) { engine_CA_CacheScreen(chunk); wolfscreen_level(); picture(chunk, 0.0f, 0.0f); }

void engine_LatchDrawPicScaledCoord(unsigned x, unsigned y, unsigned chunk);
void LatchDrawPicScaledCoord(unsigned x, unsigned y, unsigned chunk)    /* (the status bar's come here, too) */
{
    engine_LatchDrawPicScaledCoord(x, y, chunk);
    if (chunk == GETPSYCHEDPIC) picture((int)chunk, (float)(8 * x / scaleFactor), (float)(y / scaleFactor));
}

void engine_LatchDrawPic(unsigned x, unsigned y, unsigned chunk);
void LatchDrawPic(unsigned x, unsigned y, unsigned chunk)
{
    engine_LatchDrawPic(x, y, chunk);
    if (chunk == PAUSEDPIC) picture((int)chunk, (float)(8 * x), (float)y);
}

void engine_VL_BarScaledCoord(int x, int y, int w, int h, int color);
void VL_BarScaledCoord(int x, int y, int w, int h, int color)
{
    const float k = 1.0f / (float)scaleFactor, bw = (float)w * k, bh = (float)h * k;

    engine_VL_BarScaledCoord(x, y, w, h, color);
    if (bw <= 1.0f || bh <= 1.0f) return;
    if (bw >= 320.0f && bh >= 150.0f) wolfscreen_level();
    else if (color == TEXTCOLOR && bh >= 20.0f) n_items = 0;    /* a message's window: alone, else it would be too much */
    else over((float)x * k, (float)y * k, bw, bh, true);
}

static void frame(float x, float y, float w, float h, int color)
{
    if (w >= 319.0f) return;                                    /* the stripe behind a title */
    for (int i = n_items - 1; i >= 0; i--)
        if (items[i].kind == FRAME && items[i].x == x && items[i].y == y && items[i].w == w && items[i].h == h) take(i);
    add(FRAME, x, y, w, h)->color = (uint8_t)color;
}

void engine_VWB_Hlin(int x1, int x2, int y, int color);
void VWB_Hlin(int x1, int x2, int y, int color) { engine_VWB_Hlin(x1, x2, y, color); frame((float)x1, (float)y, (float)(x2 - x1), 0.0f, color); }
void engine_VWB_Vlin(int y1, int y2, int x, int color);
void VWB_Vlin(int y1, int y2, int x, int color) { engine_VWB_Vlin(y1, y2, x, color); frame((float)x, (float)y1, 0.0f, (float)(y2 - y1), color); }

/* -------------------------------------------------------------- as strokes */

static const float TALL = 1.2f; /* 320 x 200 were shown 4:3 */
static float zoom, mid_x, mid_y;
static float at_x(float x) { return (x - mid_x) * zoom; }
static float at_y(float y) { return (mid_y - y) * zoom * TALL; }

static void line(int part, float x1, float y1, float x2, float y2) { doomlines_put(DOOMLINES_LINE, 0xff, part, at_x(x1), at_y(y1), at_x(x2), at_y(y2)); }

/* In the box x, y, w: its letters h high, their foot at y, no wider than w; middle: in its middle, else from its left */
static void text(const char *s, float x, float y, float w, float h, bool middle, int part)
{
    float high = h * zoom * TALL, wide = doomlines_text_width(s, high);

    if (wide > w * zoom) { high *= w * zoom / wide; wide = w * zoom; }
    doomlines_text(s, at_x(x) + (middle ? (w * zoom - wide) / 2.0f : 0.0f), at_y(y), high, part);
}

static void drawing(const int16_t *a, float x, float y, int part)
{
    float l[4];

    for (int i = 0; wolfart_line(a, &i, l);) line(part, x + l[0], y + l[1], x + l[2], y + l[3]);
}

/* Pictures that are a text: where it is in them */
static const struct { short chunk; const char *s; float x, y, w, h; } WORDS[] = {
    { C_OPTIONSPIC, "OPTIONS", 28, 37, 104, 22 }, { C_CONTROLPIC, "CONTROL", 24, 37, 110, 22 }, { C_CUSTOMIZEPIC, "CUSTOMIZE", 10, 37, 138, 22 },
    { C_LOADGAMEPIC, "LOAD GAME", 34, 37, 168, 22 }, { C_SAVEGAMEPIC, "SAVE GAME", 34, 37, 168, 22 }, { HIGHSCORESPIC, "HIGH SCORES", 24, 41, 180, 22 },
    { C_FXTITLEPIC, "SOUND EFFECTS", 4, 13, 128, 9 }, { C_DIGITITLEPIC, "DIGITIZED SOUND", 4, 13, 128, 9 }, { C_MUSICTITLEPIC, "MUSIC", 4, 13, 128, 9 },
    { C_LEVELPIC, "LEVEL", 0, 3, 32, 7 }, { C_NAMEPIC, "NAME", 0, 3, 32, 7 }, { C_SCOREPIC, "SCORE", 0, 3, 32, 7 },
    { GETPSYCHEDPIC, "GET PSYCHED!", 8, 34, 208, 22 }, { PAUSEDPIC, "PAUSED", 4, 22, 56, 14 },
};

typedef struct { float x, y, w, h; const char *s; bool dim; } word_t;   /* x: the middle */
static const word_t TITLE[] = { { 160, 42, 236, 27, "WOLFENSTEIN" }, { 242, 78, 70, 24, "3-D" }, { 262, 176, 60, 7, "ID SOFTWARE", true } };
static const word_t CREDITS[] = { { 160, 40, 110, 14, "ID SOFTWARE" }, { 160, 52, 20, 7, "IS", true },
    { 62, 70, 90, 6, "PROGRAMMING", true }, { 62, 82, 92, 8, "JOHN CARMACK" }, { 62, 94, 92, 8, "JOHN ROMERO" },
    { 160, 70, 90, 6, "DIRECTOR", true }, { 160, 82, 80, 8, "TOM HALL" }, { 262, 70, 90, 6, "ARTIST", true }, { 262, 82, 104, 8, "ADRIAN CARMACK" },
    { 104, 112, 60, 6, "BIZ", true }, { 104, 124, 80, 8, "JAY WILBUR" }, { 220, 112, 90, 6, "COMPUTER ARTIST", true }, { 220, 124, 92, 8, "KEVIN CLOUD" },
    { 90, 148, 60, 6, "DISTRIBUTION", true }, { 90, 160, 60, 8, "APOGEE" }, { 212, 148, 60, 6, "COMPOSER", true }, { 212, 160, 100, 8, "ROBERT PRINCE" },
    { 156, 176, 120, 6, "ADDITIONAL PROGRAMMING", true }, { 156, 188, 110, 8, "JASON BLOCHOWIAK" } };
static const word_t RATED[] = { { 44, 7, 80, 5, "THIS PROGRAM HAS BEEN" }, { 44, 14, 66, 5, "VOLUNTARILY RATED" }, { 44, 34, 66, 14, "PC-13" }, { 44, 43, 62, 5, "PROFOUND CARNAGE" },
    { 44, 54, 54, 5, "BY ID SOFTWARE." } };
static const int16_t RATED_BOX[] = { 6, 20, 8, 17, 80, 17, 82, 20, 82, 44, 80, 46, 8, 46, 6, 44, 6, 20, -1, 12, 36, 76, 36, -1, -2 };

template<size_t N> static void words(const word_t (&t)[N], float x, float y)
{
    for (const word_t &a : t) text(a.s, x + a.x - a.w / 2.0f, y + a.y, a.w, a.h, true, a.dim ? DOOMLINES_DIM : DOOMLINES_OWN);
}

static char letter(int chunk)
{
    if (chunk >= L_NUM0PIC && chunk <= L_NUM9PIC) return (char)('0' + chunk - L_NUM0PIC);
    if (chunk >= L_APIC && chunk <= L_ZPIC) return (char)('A' + chunk - L_APIC);
    return chunk == L_COLONPIC ? ':' : chunk == L_PERCENTPIC ? '%' : chunk == L_EXPOINTPIC ? '!' : chunk == L_APOSTROPHEPIC ? '\'' : 0;
}

/* What an item covers, for the size of it all; false: it doesn't count (or isn't drawn) */
static bool extent(const item_t *t, float b[4])
{
    b[0] = t->x; b[1] = t->y; b[2] = t->x + t->w; b[3] = t->y + t->h;
    if (t->kind == TEXT) { b[1] += 0.12f * t->h; b[3] -= 0.2f * t->h; return true; }
    if (t->kind == FRAME) return true;
    for (const auto &w : WORDS) if (w.chunk == t->chunk) {
        b[0] = t->x + w.x; b[2] = b[0] + w.w; b[3] = t->y + w.y; b[1] = b[3] - w.h;
        return true;
    }
    if (t->chunk == L_GUYPIC || t->chunk == L_GUY2PIC) { b[0] += 22.0f; b[1] += 3.0f; return true; }
    return letter(t->chunk) || t->chunk == L_BJWINSPIC || t->chunk == PG13PIC || (t->chunk >= C_BABYMODEPIC && t->chunk <= C_HARDPIC);
}

/* As large as it fits: into the round, or a scope's screen. 0, 0 in the middle between left and right */
static void fit(void)
{
    float b[4], x1 = 1e6f, x2 = -1e6f, y1 = 1e6f, y2 = -1e6f, r = 1e6f;

    for (int i = 0; i < n_items; i++) if (extent(&items[i], b)) {
        x1 = fminf(x1, b[0]); x2 = fmaxf(x2, b[2]); y1 = fminf(y1, b[1]); y2 = fmaxf(y2, b[3]);
    }
    mid_x = 160.0f; mid_y = 100.0f; zoom = 0.0065f;
    if (x2 <= x1) { if (doomlines_wide) zoom = 0.0078f; return; }
    mid_x = (x1 + x2) / 2.0f;
    if (doomlines_wide) {
        mid_y = (y1 + y2) / 2.0f;
        zoom = fminf(0.014f, fminf(2.5f / (x2 - x1), 2.0f / TALL / fmaxf(1.0f, y2 - y1)));
        return;
    }
    for (int k = 0; k <= 20; k++) {                             /* the middle that lets it be largest */
        const float m = y1 + (y2 - y1) * (float)k / 20.0f;
        float far = 1.0f;

        for (int i = 0; i < n_items; i++) if (extent(&items[i], b))
            far = fmaxf(far, hypotf(fmaxf(b[2] - mid_x, mid_x - b[0]), TALL * fmaxf(fabsf(b[1] - m), fabsf(b[3] - m))));
        if (far < r) { r = far; mid_y = m; }
    }
    zoom = fminf(0.014f, 1.25f / r);
}

int wolfscreen_shapes(doomlines_shape_t *o, int max)
{
    int lum = 0;

    doomlines_begin(o, max);
    if (story) return -1;
    for (const SDL_Color &c : curpal) if (c.r + c.g + c.b > lum) lum = c.r + c.g + c.b;
    if (lum < 190) return 0;                                    /* faded out */
    if (!n_items) return -2;
    const float light = fminf(1.0f, (float)lum / 700.0f);
    fit();
    for (int i = 0; i < n_items; i++) {
        const item_t *t = &items[i];

        doomlines_light = (uint8_t)(16.0f * light);
        if (t->kind == FRAME) { line(DOOMLINES_DIM, t->x, t->y, t->x + t->w, t->y + t->h); continue; }
        if (t->kind == TEXT) {
            const bool plain = t->color == TEXTCOLOR || t->color == READCOLOR || t->color == 0x6b;

            if (plain) doomlines_light = (uint8_t)(8.0f * light);
            if (t->s[0] == '\x80') line(DOOMLINES_OWN, t->x, t->y + 0.12f * t->h, t->x, t->y + 0.8f * t->h);
            else text(t->s, t->x, t->y + 0.8f * t->h, t->w, 0.68f * t->h, false, t->color == DEACTIVE ? DOOMLINES_DIM : DOOMLINES_OWN);
            continue;
        }
        if (t->chunk == L_PERCENTPIC) {                         /* the clock's font has none */
            static const int16_t PERCENT[] = { 3, 14, 13, 2, -1, 3, 4, 5, 4, -1, 11, 12, 13, 12, -1, -2 };
            drawing(PERCENT, t->x, t->y, DOOMLINES_OWN);
            continue;
        }
        if (const char c = letter(t->chunk)) {
            const char s[2] = { c, 0 };
            text(s, t->x, t->y + 14.0f, t->w, 12.0f, true, DOOMLINES_OWN);
            continue;
        }
        for (const auto &w : WORDS) if (w.chunk == t->chunk) text(w.s, t->x + w.x, t->y + w.y, w.w, w.h, true, DOOMLINES_OWN);
        if (t->chunk == CREDITSPIC) words(CREDITS, 0.0f, 0.0f);
        else if (t->chunk == PG13PIC) { words(RATED, t->x, t->y); drawing(RATED_BOX, t->x, t->y, DOOMLINES_OWN); }
        else if (t->chunk == TITLEPIC) {
            if (doomlines_wide) { zoom = 0.0081f; mid_y = 106.0f; }     /* from edge to edge */
            else { zoom = 0.0076f; mid_x = 155.0f; mid_y = 110.0f; }
            words(TITLE, 0.0f, 0.0f);
            for (int k = 0; k < 3; k++) drawing(wolfart_picture(TITLEPIC, k), 0.0f, 0.0f, k < 2 ? DOOMLINES_OWN : DOOMLINES_DIM);
        } else for (int k = 0; k < 2; k++) {
            const bool dim = t->chunk == C_NOTSELECTEDPIC || (t->chunk == C_SELECTEDPIC && !k);

            drawing(wolfart_picture(t->chunk, k), t->x, t->y - (t->chunk == L_GUY2PIC ? 1.0f : 0.0f), dim ? DOOMLINES_DIM : DOOMLINES_OWN);
        }
    }
    return doomlines_count();
}
