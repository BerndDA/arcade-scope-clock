/* See jacksys.h. GPL-2.0-or-later, as FITD. */
#include "common.h"

#include <float.h>
#include <math.h>

#include <algorithm>
#include <map>

#include "jackart.h"
#include "jackdemo.h"
#include "jackfly.h"
#include "jackroom.h"
#include "jacksys.h"

uint8_t jack_palette[256][3];
uint32_t jack_masks[320 * 200];

/* What the engine expects of its own SDL and bgfx files */
unsigned char frontBuffer[320 * 200], physicalScreen[320 * 200];
std::array<unsigned char, 320 * 200> uiLayer;
struct SDL_Window *gWindowBGFX;
bool debuggerVar_debugMenuDisplayed, debuggerVar_drawModelZv, debuggerVar_drawCameraCoverZone, debuggerVar_noHardClip, debuggerVar_topCamera, debuggerVar_useBlackBG, debuggerVar_fastForward;
long int debufferVar_topCameraZoom = -4000;
extern "C" {
char homePath[512];
void Sound_Quit(void) {}
int FitdMain(int argc, char *argv[]);
}
void detectGame(void);
int initBgfxGlue(int, char **) { return 1; }

bool fileExists(const char *name)
{
    FILE *f = fopen(name, "rb");

    if (f) fclose(f);
    return f != NULL;
}

/* The engine is single-threaded here: its frame ends, the program around it looks at it, a new one starts */
static unsigned ticks = 1;
void (*jack_record)(void);                      /* the keys of the engine's next frame are there */
static std::vector<uint8_t> own;                /* in the trial: the game's picture by its own camera */
static bool have_own;
u32 osystem_startOfFrame(void) { jack_new(); return ticks ? ticks : 1; }
void osystem_endOfFrame(void) { 
    static const bool wanted = getenv("JACK_FOLLOW") != NULL;           /* JACK_FOLLOW=1: the trial of jackfly.h */

    jackfly_follow = wanted;
    if (wanted) { own.resize(JACK_W * JACK_H * 4); have_own = false; jack_picture(own.data()); have_own = true; }
    const unsigned t = jackfly(jack_frame, ticks);
    ticks = jackdemo_frame(t ? t : jack_frame());
    if (jack_record) { jack_record(); ticks = JACKDEMO_TICKS; }
}

/* The flights between the cameras (jackfly.cpp); JACK_FLY=0: cuts, as the game has them */
const fly_data *jackfly_data(void)
{
    static const bool wanted = !getenv("JACK_FLY") || atoi(getenv("JACK_FLY"));
    static const fly_data *d = wanted ? jackfly_make(NULL) : NULL;

    return d;
}
int jackroom_camera(void) { return jackart_camera(physicalScreen); }

void osystem_startFrame(void) {}
void osystem_stopFrame(void) {}
void osystem_drawBackground(void) {}
void osystem_cleanScreenKeepZBuffer(void) {}
void osystem_refreshFrontTextureBuffer(void) {}
void osystem_flip(unsigned char *) {}
void osystem_delay(int) {}

void osystem_CopyBlockPhys(unsigned char *from, int left, int top, int right, int bottom)
{
    for (int y = top; y < std::min(bottom, 200); y++) memcpy(physicalScreen + y * 320 + left, from + y * 320 + left, (size_t)(std::min(right, 320) - left));
}

void osystem_setPalette(u8 *p) { memcpy(jack_palette, p, sizeof jack_palette); }
void osystem_setPalette(palette_t *p) { memcpy(jack_palette, p->data(), sizeof jack_palette); }

/* ---- The primitives ---- */

void osystem_fillPoly(float *p, int n, unsigned char color, u8 material) { jack_poly(p, n, color, material); }
void osystem_draw3dLine(float x1, float y1, float z1, float x2, float y2, float z2, unsigned char color)
{
    const float p[6] = { x1, y1, z1, x2, y2, z2 };

    jack_line(p, color);
}

void osystem_draw3dQuad(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, float x4, float y4, float z4, unsigned char color, int)
{
    osystem_draw3dLine(x1, y1, z1, x2, y2, z2, color);
    osystem_draw3dLine(x2, y2, z2, x3, y3, z3, color);
    osystem_draw3dLine(x3, y3, z3, x4, y4, z4, color);
    osystem_draw3dLine(x4, y4, z4, x1, y1, z1, color);
}

void osystem_drawPoint(float x, float y, float z, u8 color, u8 material, float size)
{
    const float p[3] = { x, y, z };

    jack_ball(p, color, material, size);
}

void osystem_drawSphere(float x, float y, float z, u8 color, u8 material, float size) { osystem_drawPoint(x, y, z, color, material, size); }
void osystem_flushPendingPrimitives(void) { jack_body_end(); }          /* after each body */

/* ---- What is in front of a figure ---- */

static std::map<std::pair<int, int>, std::vector<uint16_t>> masks;      /* by room and number, as jack_hide() takes them */
static int clip[4];

void osystem_createMask(const std::array<u8, 320 * 200> &m, int room, int k, int, int, int, int)
{
    if (room == 0 && k == 0) { masks.clear(); memset(jack_masks, 0, sizeof jack_masks); }
    std::vector<uint16_t> &o = masks[{ room, k }];
    std::vector<uint16_t> runs;

    o = { 0, 200, 0 };
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320;) {
            const int from = x;
            while (x < 320 && m[(size_t)(y * 320 + x)]) x++;
            if (x > from) { runs.push_back((uint16_t)from); runs.push_back((uint16_t)x); }
            else x++;
        }
        o.push_back((uint16_t)(runs.size() / 2));
    }
    o.insert(o.end(), runs.begin(), runs.end());
    const int bit = (int)masks.size() - 1;
    for (int i = 0; i < 320 * 200; i++) if (m[(size_t)i]) jack_masks[i] |= 1u << (bit & 31);
}

void osystem_setClip(float l, float t, float r, float b) { clip[0] = (int)l; clip[1] = (int)t; clip[2] = (int)r; clip[3] = (int)b; }
void osystem_clearClip(void) {}

void osystem_drawMask(int room, int k)
{
    const auto m = masks.find({ room, k });

    if (m != masks.end()) jack_hide(m->second.data(), clip[0], clip[1], clip[2], clip[3]);
}

/* ---- The game's own picture ---- */

void jack_picture(uint8_t *out)
{
    if (have_own) { memcpy(out, own.data(), own.size()); return; }
    jack_see();
    for (int y = 0; y < JACK_H; y++) for (int x = 0; x < JACK_W; x++, out += 4) {
        const int o = y / JACK_FINE * 320 + x / JACK_FINE, id = jack_ids[y][x];
        int c = physicalScreen[o];

        if (id) {
            const jack_prim &p = jack_prims[id - 1];
            float a = 0.0f;

            c = p.color;
            if (p.kind == JACK_POLY && p.material >= 3 && p.material <= 6) {    /* its colour's sixteen shades, across or down */
                float lo = FLT_MAX, hi = -FLT_MAX;

                for (int i = 0; i < p.n; i++) {
                    const jack_point &q = jack_points[p.first + i];
                    const float v = p.material == 4 || p.material == 5 ? q.y : q.x;
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
                if (p.material == 4 || p.material == 5) a = (float)(c & 15) + ((float)y / JACK_FINE - lo) * (p.material == 5 ? 0.5f : 1.0f);
                else a = 15.0f * ((float)x / JACK_FINE - lo) / std::max(1.0f, hi - lo);
                int s = (int)fabsf(a) % 32;
                if (s > 15) s = 31 - s;
                c = (c & 0xf0) | (p.material == 6 ? 15 - s : s);
            } else if (p.kind == JACK_BALL && p.material == 3) {
                a = ((float)x / JACK_FINE - jack_points[p.first].x) / std::max(0.5f, p.size * 1.2f);
                c = (c & 0xf0) | std::clamp((int)(7.5f + 7.5f * a), 0, 15);
            }
        }
        if (uiLayer[(size_t)o]) c = uiLayer[(size_t)o];
        out[0] = jack_palette[c][2];
        out[1] = jack_palette[c][1];
        out[2] = jack_palette[c][0];
        out[3] = 0;
    }
}

/* (the engine's palette: the one shown may be fading) */
int jackroom(const jack_mark **m) { return jackroom_marks(physicalScreen, currentGamePalette[0].data(), jack_masks, m); }

/* ---- Sound ---- */

void osystem_playSample(char *p, int size) { jack_sound((const unsigned char *)p, size); }
int osystem_playTrack(int) { return 0; }
void osystem_playAdlib(void) {}

/* The game's last command but one has one number, the engine reads three, as in the later games: back, and its last
   pictures come */
void playSequence(int, int, int) { currentLifePtr -= 4; }

void jack_run(void)
{
    detectGame();
    FitdMain(0, NULL);
}
