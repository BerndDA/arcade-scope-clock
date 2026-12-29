/*
 * The engine's screens without a pixel (screen.cpp, palette.cpp, aitdBox.cpp, osystem*.cpp): a screen only knows which
 * picture was put there, whose strokes lie in the flash; its polygons go to jackseen.cpp, its texts to jacklines.cpp, a
 * window's frame becomes lines. And its sampled sounds, as one stream. GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include <math.h>

#include <atomic>

#include "data.h"
#include "jackdemo.h"
#include "jackfly.h"
#include "jacklines.h"
#include "jackroom.h"
#include "jackseen.h"
#include "lean_music.h"
#include "lean_screen.h"

lean_layer uiLayer;
unsigned char frontBuffer[4];
struct SDL_Window *gWindowBGFX;

/* ---- The screens ---- */

#define EXTRAS 48
static struct { int picture, n; jack_mark m[EXTRAS]; } drawn, shown;    /* the windows on logicalScreen, and what is seen */

static bool logical(const void *p) { return p == (void *)logicalScreen; }

char *jack_screen(void) { return (char *)calloc(1, sizeof(int)); }
void jack_put(void *p, int picture)
{
    memcpy(p, &picture, sizeof picture);
    if (logical(p)) drawn.n = 0;
}
void jack_blank(void *p) { jack_put(p, 0); }
void setupScreen(void) { logicalScreen = jack_screen(); }
void flushScreen(void) { jack_blank(logicalScreen); uiLayer.fill(0); }
void FastCopyScreen(void *from, void *to) { int p; memcpy(&p, from, sizeof p); jack_put(to, p); }

void osystem_CopyBlockPhys(unsigned char *from, int, int, int, int)
{
    if (logical(from)) shown = drawn; else shown.n = 0;
    memcpy(&shown.picture, from, sizeof shown.picture);
}

/* ITD_RESS: 0 and 1 are the window's parts and the font */
int lean_picture(const char *name, int index) { return !strcmp(name, "CAMERA16") ? 1 + index : !strcmp(name, "ITD_RESS") && index >= 2 ? 100 + index : 0; }

int jackroom(const jack_mark **m)
{
    static jack_mark all[EXTRAS];
    uint32_t size = 0;

    if (shown.n) { memcpy(all, shown.m, sizeof all); *m = all; return shown.n; }        /* windows cover the picture */
    if (shown.picture) *m = (const jack_mark *)lean_data(shown.picture < 100 ? "CAMERA16" : "ITD_RESS", shown.picture % 100 - (shown.picture < 100), &size);
    return (int)(size / sizeof(jack_mark));
}

/* ---- Windows and texts ---- */

void lean_layer::fill(int) { jacklines_wipe(0, 0, 319, 199); }
void AffRect(int x1, int y1, int x2, int y2, char) { jacklines_wipe(x1, y1, x2, y2); }
void cleanClip(void) { jacklines_wipe(clipLeft, clipTop, clipRight, clipBottom); }

static void extra(float a, float b, float c, float d) { if (drawn.n < EXTRAS) drawn.m[drawn.n++] = { false, a, b, c, d }; }

/* aitdBox.cpp's window: the frame, the room inside for texts */
void AffBigCadre(int x, int y, int width, int height)
{
    const float l = (float)(x - width / 2) + 4.0f, r = (float)(x + width / 2) - 5.0f, t = (float)(y - height / 2) + 4.0f, b = (float)(y + height / 2) - 5.0f;
    int n = 0;

    /* what it covers is gone */
    for (int i = 0; i < drawn.n; i++) {
        const jack_mark &m = drawn.m[i];
        if (std::min(m.a, m.c) < l || std::max(m.a, m.c) > r || std::min(m.b, m.d) < t || std::max(m.b, m.d) > b) drawn.m[n++] = m;
    }
    drawn.n = n;
    extra(l, t, r, t);
    extra(r, t, r, b);
    extra(r, b, l, b);
    extra(l, b, l, t);
    WindowX1 = x - width / 2 + 8;
    WindowY1 = y - height / 2 + 8;
    WindowX2 = x + width / 2 - 9;
    WindowY2 = y + height / 2 - 9;
    AffRect(WindowX1, WindowY1, WindowX2, WindowY2, 0);
    SetClip(WindowX1, WindowY1, WindowX2, WindowY2);
}

/* Of the window's small pictures only the arrows: there is more below (9), above (10), a next (11, 14), a last page */
void AffSpfI(int left, int top, int i, char *)
{
    const float x = (float)left + 7.0f, y = (float)top + 5.0f, s = i == 9 || i == 11 || i == 14 ? 4.0f : -4.0f;

    if (i < 9 || i > 14) return;
    if (i <= 10) { extra(x - 5.0f, y - s, x, y + s); extra(x, y + s, x + 5.0f, y - s); }
    else { extra(x - s, y - 5.0f, x + s, y); extra(x + s, y, x - s, y + 5.0f); }
}

/* JACK.cpp's: a page on the picture of a book */
void JACK_ReadBook(int index, int)
{
    LoadPak("ITD_RESS", 2, aux);
    turnPageFlag = 1;
    Lire(index, 60, 10, 245, 190, 0, 124, 124);
}

/* Colours: a stroke has only its light */
void loadPalette(void) {}
void paletteFill(palette_t &, unsigned char, unsigned char, unsigned) {}
void setPalette(palette_t &) {}
void copyPalette(void *, palette_t &) {}
void copyPalette(palette_t &, palette_t &) {}
void convertPaletteIfRequired(palette_t &) {}
void SetLevelDestPal(palette_t &, palette_t &, int) {}
void osystem_setPalette(palette_t *) {}
void osystem_setPalette(u8 *) {}

/* ---- Frames ---- */

static unsigned ticks = 1;
u32 osystem_startOfFrame(void) { jack_new(); return ticks ? ticks : 1; }
void osystem_endOfFrame(void) { const unsigned t = jackfly(lean_frame, ticks); ticks = jackdemo_frame(t ? t : lean_frame()); }
const fly_data *jackfly_data(void)
{
    static const fly_data *d = (const fly_data *)lean_data("FLIGHTS", -1, NULL);

    return d;
}
/* With a window over it none: else the camera behind draws the room into the window */
int jackroom_camera(void) { return !shown.n && shown.picture >= 1 && shown.picture <= FLY_CAMERAS ? shown.picture - 1 : -1; }
void osystem_startFrame(void) {}
void osystem_stopFrame(void) {}
void osystem_drawBackground(void) {}
void osystem_refreshFrontTextureBuffer(void) {}
void osystem_flip(unsigned char *) {}

void lean_demo_start(void) { jackdemo_start(); }
bool lean_demo_on(void) { return jackdemo_on(); }
bool lean_flight(void) { return jackfly_on(); }
/* For the engine: this figure needs no drawing, it is not to be seen */
bool lean_elsewhere(int acts)
{
    if (acts || !jackfly_follows()) return false;       /* one that hits needs it: where its hand is */
    BBox3D1 = BBox3D2 = 32000;
    BBox3D3 = BBox3D4 = -32000;
    return true;
}
int lean_shapes(int max) { return jacklines_shapes(NULL, max); }
const int *lean_most(void)
{
    static int most[4];

    most[0] = std::max(most[0], jack_n_prims);
    most[1] = std::max(most[1], jack_n_points);
    most[2] = std::max(most[2], jack_n_bodies);
    most[3] = jack_lost;
    return most;
}

void osystem_fillPoly(float *p, int n, unsigned char color, u8 material) { jack_poly(p, n, color, material); }
void osystem_draw3dLine(float x1, float y1, float z1, float x2, float y2, float z2, unsigned char color)
{
    const float p[6] = { x1, y1, z1, x2, y2, z2 };

    jack_line(p, color);
}
void osystem_draw3dQuad(float, float, float, float, float, float, float, float, float, float, float, float, unsigned char, int) {}
void osystem_drawPoint(float x, float y, float z, u8 color, u8 material, float size)
{
    const float p[3] = { x, y, z };

    jack_ball(p, color, material, size);
}
void osystem_drawSphere(float x, float y, float z, u8 color, u8 material, float size) { osystem_drawPoint(x, y, z, color, material, size); }
void osystem_flushPendingPrimitives(void) { jack_body_end(); }
void AffHyb(int, int, int, struct sHybrid *) {}        /* the pictures' own animations: pixels */

/* What in a picture stands before a figure: for each room and mask jack_hide()'s runs (tools/pack.cpp) */
static const uint32_t *masks;
static int clip[4];
void loadMask(int camera) { masks = (const uint32_t *)lean_data("MASK16", camera, NULL); }
void osystem_setClip(float l, float t, float r, float b) { clip[0] = (int)l; clip[1] = (int)t; clip[2] = (int)r; clip[3] = (int)b; }
void osystem_clearClip(void) {}
void osystem_drawMask(int room, int k)
{
    if (masks && masks[room]) jack_hide((const uint16_t *)((const char *)masks + ((const uint32_t *)((const char *)masks + masks[room]))[k]), clip[0], clip[1], clip[2], clip[3]);
}

/* ---- Sound: VOC files in the flash, played from there ---- */

#define VOICES 4
static struct { const uint8_t *volatile at; const uint8_t *end; uint32_t step, part, since; } voices[VOICES];

static struct { char *p; int size; } last_sound;
void lean_sound_again(void) { if (last_sound.p) osystem_playSample(last_sound.p, last_sound.size); }

void osystem_playSample(char *p, int size)
{
    const uint8_t *v = (const uint8_t *)p;
    static uint32_t plays;

    if (size < 34 || v[26] != 1) return;
    last_sound = { p, size };
    const int n = std::min((v[27] | v[28] << 8 | v[29] << 16) - 2, size - 32), hz = 1000000 / (256 - v[30]);
    auto *o = &voices[0];
    for (auto &x : voices) if (!x.at) { o = &x; break; } else if (x.since < o->since) o = &x;
    if (n < 2) return;
    o->at = NULL;
    std::atomic_signal_fence(std::memory_order_seq_cst);
    o->end = v + 32 + n;
    o->step = (uint32_t)(((uint64_t)hz << 16) / LEAN_SOUND_HZ);
    o->part = 0;
    o->since = ++plays;
    std::atomic_signal_fence(std::memory_order_seq_cst);
    o->at = v + 32;
}

#define PART 32
#define MUSIC 26.0f                             /* a voice of the song at its loudest, of 127: Wolfenstein's */
static bool mix(uint8_t *out, int n)
{
    static bool on;
    float music[PART] = {};
    bool any = lean_music(music, n);

    for (auto &v : voices) any |= v.at != NULL;
    if (!any && !on) return false;
    const float loud = MUSIC * lean_music_gain();
    const int sounds = (int)(256.0f * lean_sound_gain());
    for (int i = 0; i < n; i++) {
        int s = 0;

        for (auto &v : voices) if (const uint8_t *p = v.at) {
            s += (p[0] - 128) + (((p[1] - p[0]) * (int)v.part) >> 16);
            v.part += v.step;
            p += v.part >> 16;
            v.part &= 0xffff;
            v.at = p + 1 < v.end ? p : NULL;
        }
        out[i] = (uint8_t)std::clamp(((s * sounds) >> 8) + (int)lrintf(music[i] * loud) + 128, 0, 255);
    }
    on = any;                                   /* once more after the last: silence */
    return true;
}
bool lean_sound(uint8_t *out, int n)
{
    bool any = false;

    for (int k; n > 0; out += k, n -= k) {
        k = std::min(n, PART);
        if (mix(out, k)) any = true; else memset(out, 128, (size_t)k);
    }
    return any;
}

/* ---- Keys ---- */

bool lean_running;
void lean_keys(int joy, bool click, int k)
{
    JoyD = (char)joy;
    Click = click;
    key = (char)k;
}
