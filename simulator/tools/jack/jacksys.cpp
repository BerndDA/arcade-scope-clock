/* See jacksys.h. GPL-2.0-or-later, as FITD. */
#include "common.h"

#include <float.h>
#include <math.h>

#include <algorithm>

#include "jacksys.h"

std::vector<jack_prim> jack_prims;
std::vector<jack_point> jack_points;
uint16_t jack_ids[JACK_H][JACK_W];
int jack_bodies;
uint8_t jack_palette[256][3];
uint32_t jack_masks[320 * 200];
static float depth[JACK_H][JACK_W];
static int clip[4] = { 0, 0, JACK_W, JACK_H };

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

static void frame_new(void)
{
    jack_prims.clear();
    jack_points.clear();
    jack_bodies = 0;
    memset(jack_ids, 0, sizeof jack_ids);
    std::fill(&depth[0][0], &depth[0][0] + JACK_W * JACK_H, FLT_MAX);
}

/* The engine is single-threaded here: its frame ends, the program around it looks at it, a new one starts */
static unsigned ticks = 1;
u32 osystem_startOfFrame(void) { frame_new(); return ticks ? ticks : 1; }
void osystem_endOfFrame(void) { ticks = jack_frame(); }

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

static void mark(int x, int y, float z, uint16_t id)
{
    if (x < clip[0] || y < clip[1] || x >= clip[2] || y >= clip[3] || z > depth[y][x]) return;
    depth[y][x] = z;
    jack_ids[y][x] = id;
}

static uint16_t add(int kind, const float *p, int n, int color, int material, float size)
{
    if (jack_prims.size() >= 0xfffe) return 0;
    jack_prims.push_back({ (uint8_t)kind, (uint8_t)color, (uint8_t)material, (uint8_t)jack_bodies, (uint16_t)n, (uint32_t)jack_points.size(), size });
    for (int i = 0; i < n; i++) jack_points.push_back({ p[3 * i], p[3 * i + 1], p[3 * i + 2] });
    return (uint16_t)jack_prims.size();
}

/* 1 / z is what is even over a polygon on the screen */
static void triangle(const jack_point *a, const jack_point *b, const jack_point *c, uint16_t id)
{
    const float k = JACK_FINE, ax = a->x * k, ay = a->y * k, bx = b->x * k, by = b->y * k, cx = c->x * k, cy = c->y * k;
    const float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);

    if (fabsf(area) < 1e-6f) return;
    const int x1 = std::max(0, (int)floorf(std::min({ ax, bx, cx }))), x2 = std::min(JACK_W - 1, (int)ceilf(std::max({ ax, bx, cx })));
    const int y1 = std::max(0, (int)floorf(std::min({ ay, by, cy }))), y2 = std::min(JACK_H - 1, (int)ceilf(std::max({ ay, by, cy })));

    for (int y = y1; y <= y2; y++) for (int x = x1; x <= x2; x++) {
        const float px = (float)x + 0.5f, py = (float)y + 0.5f;
        const float u = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / area, v = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) / area, w = 1.0f - u - v;

        if (u < 0.0f || v < 0.0f || w < 0.0f) continue;
        mark(x, y, 1.0f / (u / a->z + v / b->z + w / c->z), id);
    }
}

void osystem_fillPoly(float *p, int n, unsigned char color, u8 material)
{
    float area = 0.0f;

    for (int i = 0; i < n; i++) {
        const float *a = p + 3 * i, *b = p + 3 * ((i + 1) % n);

        if (a[2] <= 0.0f) return;                               /* (behind the eye: the engine puts it at -10000) */
        area += a[0] * b[1] - b[0] * a[1];
    }
    const uint16_t id = add(JACK_POLY, p, n, color, material, area);
    if (!id || area <= 0.0f) return;                            /* its back */
    const jack_point *q = &jack_points[jack_prims.back().first];
    for (int i = 2; i < n; i++) triangle(q, q + i - 1, q + i, id);
}

void osystem_draw3dLine(float x1, float y1, float z1, float x2, float y2, float z2, unsigned char color)
{
    const float p[6] = { x1, y1, z1, x2, y2, z2 };

    if (z1 < 0.0f || z2 < 0.0f || fabsf(x1) > 5000.0f || fabsf(x2) > 5000.0f) return;
    const uint16_t id = add(JACK_LINE, p, 2, color, 0, 0.0f);
    const int n = (int)(JACK_FINE * std::max(fabsf(x2 - x1), fabsf(y2 - y1))) + 1;
    for (int i = 0; id && i <= n; i++) {
        const float t = (float)i / (float)n;
        mark((int)floorf(JACK_FINE * (x1 + (x2 - x1) * t)), (int)floorf(JACK_FINE * (y1 + (y2 - y1) * t)), z1 + (z2 - z1) * t, id);
    }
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

    if (z <= 0.0f) return;
    const uint16_t id = add(JACK_BALL, p, 1, color, material, size);
    const float r = size * JACK_FINE, cx = x * JACK_FINE, cy = y * JACK_FINE, rx = std::max(r * 1.2f, 0.5f), ry = std::max(r, 0.5f);     /* round on a 4:3 screen */
    for (int b = std::max(0, (int)(cy - ry)); id && b <= std::min(JACK_H - 1, (int)(cy + ry)); b++) for (int a = std::max(0, (int)(cx - rx)); a <= std::min(JACK_W - 1, (int)(cx + rx)); a++) {
        const float u = ((float)a + 0.5f - cx) / rx, v = ((float)b + 0.5f - cy) / ry;
        if (u * u + v * v <= 1.0f) mark(a, b, z, id);
    }
}

void osystem_drawSphere(float x, float y, float z, u8 color, u8 material, float size) { osystem_drawPoint(x, y, z, color, material, size); }

void osystem_flushPendingPrimitives(void)       /* after each body */
{
    if (!jack_prims.empty() && jack_prims.back().body == jack_bodies && jack_bodies < 255) jack_bodies++;
}

/* ---- What is in front of a figure ---- */

static std::vector<std::vector<std::array<u8, 320 * 200>>> masks;

void osystem_createMask(const std::array<u8, 320 * 200> &m, int room, int k, int, int, int, int)
{
    if (room == 0 && k == 0) { masks.clear(); memset(jack_masks, 0, sizeof jack_masks); }
    if ((int)masks.size() <= room) masks.resize((size_t)room + 1);
    if ((int)masks[(size_t)room].size() <= k) masks[(size_t)room].resize((size_t)k + 1);
    masks[(size_t)room][(size_t)k] = m;
    int bit = k;
    for (int r = 0; r < room; r++) bit += (int)masks[(size_t)r].size();
    for (int i = 0; i < 320 * 200; i++) if (m[(size_t)i]) jack_masks[i] |= 1u << (bit & 31);
}

void osystem_setClip(float l, float t, float r, float b)
{
    clip[0] = std::max(0, (int)(JACK_FINE * (l - 1.0f)));
    clip[1] = std::max(0, (int)(JACK_FINE * (t - 1.0f)));
    clip[2] = std::min(JACK_W, (int)(JACK_FINE * (r + 1.0f)));
    clip[3] = std::min(JACK_H, (int)(JACK_FINE * (b + 1.0f)));
}

void osystem_clearClip(void) { clip[0] = clip[1] = 0; clip[2] = JACK_W; clip[3] = JACK_H; }

void osystem_drawMask(int room, int k)
{
    if (room >= (int)masks.size() || k >= (int)masks[(size_t)room].size()) return;
    const auto &m = masks[(size_t)room][(size_t)k];

    for (int y = clip[1]; y < clip[3]; y++) for (int x = clip[0]; x < clip[2]; x++)
        if (m[(size_t)(y / JACK_FINE * 320 + x / JACK_FINE)]) jack_ids[y][x] = 0;
}

/* ---- The game's own picture ---- */

void jack_picture(uint8_t *out)
{
    for (int y = 0; y < JACK_H; y++) for (int x = 0; x < JACK_W; x++, out += 4) {
        const int o = y / JACK_FINE * 320 + x / JACK_FINE, id = jack_ids[y][x];
        int c = physicalScreen[o];

        if (id) {
            const jack_prim &p = jack_prims[(size_t)id - 1];
            float a = 0.0f;

            c = p.color;
            if (p.kind == JACK_POLY && p.material >= 3 && p.material <= 6) {    /* its colour's sixteen shades, across or down */
                float lo = FLT_MAX, hi = -FLT_MAX;

                for (int i = 0; i < p.n; i++) {
                    const jack_point &q = jack_points[p.first + (uint32_t)i];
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

/* ---- Sound ---- */

void osystem_playSample(char *p, int size) { jack_sound((const unsigned char *)p, size); }
int osystem_playTrack(int) { return 0; }
void osystem_playAdlib(void) {}

void jack_run(void)
{
    detectGame();
    FitdMain(0, NULL);
}
