/*
 * The engine's screen (id_vl.cpp, id_vh.cpp, and what wl_draw.cpp paints) without pixels: the texts' widths, the
 * palette for the fades, and word to the platform that there is something new. What is on the screen notes
 * wolfscreen.cpp; what a level shows, wolflines.cpp reads from the game's state, for which the engine still has to
 * follow its rays: they decide what the player sees and who sees him. GPL-2.0, as Intenseflow.
 */
#include "wl_def.h"
#undef abs

#include "wolfscreen.h"
#include "lean_game.h"

SDL_Window *window;
static SDL_Surface blank = { 320, 200, 320, NULL };
SDL_Surface *screen = &blank, *screenBuffer = &blank, *curSurface = &blank, *latchpics[NUMLATCHPICS];
boolean fullscreen, aspect, screenfaded;
unsigned screenWidth = 320, screenHeight = 200, screenPitch = 320, bufferPitch = 320, curPitch = 320, scaleFactor = 1, bordercolor;
SDL_Color gamepal[256], curpal[256];

pictabletype *pictable;
int px, py, fontnumber;
byte fontcolor, backcolor;

extern short *pixelangle;
extern int *wallheight;

/* ---------------------------------------------------------------- palette */

#define RGB(r, g, b) { (Uint8)((r) * 255 / 63), (Uint8)((g) * 255 / 63), (Uint8)((b) * 255 / 63), 255 }
static const SDL_Color wolfpal[256] = {
#include "wolfpal.inc"
};

void SignonScreen(void)
{
    static short angles[320];
    static int heights[320];

    pixelangle = angles;
    wallheight = heights;
    memcpy(gamepal, wolfpal, sizeof gamepal);
    memcpy(curpal, wolfpal, sizeof curpal);
}
void VL_Shutdown(void) {}
void VL_Flip(void) { lean_shown(LEAN_SCREEN); }
void VH_Startup(void) {}
void VH_UpdateScreen(void) { VL_Flip(); }
void LoadLatchMem(void) {}
void FreeLatchMem(void) {}

void VL_SetPalette(SDL_Color *p, bool show)
{
    memcpy(curpal, p, sizeof curpal);
    if (show) VL_Flip();
}
void VL_GetPalette(SDL_Color *p) { memcpy(p, curpal, sizeof curpal); }
void VL_ConvertPalette(byte *s, SDL_Color *d, int n) { for (int i = 0; i < n; i++, s += 3) d[i] = RGB(s[0], s[1], s[2]); }
void VL_GetColor(int c, int *r, int *g, int *b) { *r = curpal[c].r; *g = curpal[c].g; *b = curpal[c].b; }

/* Fewer steps than the engine's 30: each is a picture */
#define STEPS 8
static void fade(const SDL_Color *to, SDL_Color plain)
{
    static SDL_Color from[256];

    memcpy(from, curpal, sizeof from);
    for (int i = 1; i <= STEPS; i++) {
        for (int k = 0; k < 256; k++) {
            const SDL_Color a = from[k], b = to ? to[k] : plain;
            curpal[k] = { (Uint8)(a.r + (b.r - a.r) * i / STEPS), (Uint8)(a.g + (b.g - a.g) * i / STEPS), (Uint8)(a.b + (b.b - a.b) * i / STEPS), 255 };
        }
        VL_Flip();
        SDL_Delay(30);
    }
}
void VL_FillPalette(int r, int g, int b) { for (SDL_Color &c : curpal) c = { (Uint8)r, (Uint8)g, (Uint8)b, 255 }; VL_Flip(); }
void VL_FadeOut(int a, int b, int red, int green, int blue, int steps)
{
    (void)a; (void)b; (void)steps;
    fade(NULL, RGB(red, green, blue));
    screenfaded = true;
}
void VL_FadeIn(int a, int b, SDL_Color *p, int steps)
{
    (void)a; (void)b; (void)steps;
    fade(p, {});
    screenfaded = false;
}
/* The old picture going pixel by pixel: as long as that took */
boolean FizzleFade(SDL_Surface *s, int x, int y, unsigned w, unsigned h, unsigned frames, boolean abortable)
{
    const Uint32 since = GetTimeCount();

    (void)s; (void)x; (void)y; (void)w; (void)h;
    IN_StartAck();
    while (GetTimeCount() - since < frames) {
        if (abortable && IN_CheckAck()) return true;
        SDL_Delay(5);
    }
    return false;
}

/* ------------------------------------------------------- texts and pictures */

void VWL_MeasureString(const char *s, word *w, word *h, fontstruct *f)
{
    *h = (word)f->height;
    for (*w = 0; *s; s++) *w = (word)(*w + (Uint8)f->width[(Uint8)*s]);
}
void VW_MeasurePropString(const char *s, word *w, word *h) { VWL_MeasureString(s, w, h, (fontstruct *)(void *)grsegs[STARTFONT + fontnumber]); }

/* What wolfscreen.cpp calls after its notes */
void engine_VWB_DrawPropString(const char *s)
{
    word w, h;

    VW_MeasurePropString(s, &w, &h);
    px += w;
}
void engine_VWB_DrawPic(int x, int y, int c) { (void)x; (void)y; (void)c; }
void engine_CA_CacheScreen(int c) { (void)c; }
void engine_LatchDrawPicScaledCoord(unsigned x, unsigned y, unsigned c) { (void)x; (void)y; (void)c; }
void engine_LatchDrawPic(unsigned x, unsigned y, unsigned c) { (void)x; (void)y; (void)c; }
void engine_VL_BarScaledCoord(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void engine_VWB_Hlin(int a, int b, int y, int c) { (void)a; (void)b; (void)y; (void)c; }
void engine_VWB_Vlin(int a, int b, int x, int c) { (void)a; (void)b; (void)x; (void)c; }

void VWB_Bar(int x, int y, int w, int h, int c) { VW_Bar(x, y, w, h, c); }
void VWB_Plot(int x, int y, int c) { (void)x; (void)y; (void)c; }
void VWB_DrawTile8(int x, int y, int t) { (void)x; (void)y; (void)t; }
void VWB_DrawPicScaledCoord(int x, int y, int c) { (void)x; (void)y; (void)c; }
void VL_Plot(int x, int y, int c) { (void)x; (void)y; (void)c; }
void VL_Hlin(unsigned x, unsigned y, unsigned w, int c) { (void)x; (void)y; (void)w; (void)c; }
void VL_Vlin(int x, int y, int h, int c) { (void)x; (void)y; (void)h; (void)c; }
byte VL_GetPixel(int x, int y) { (void)x; (void)y; return 0; }
byte *VL_LockSurface(SDL_Surface *s) { (void)s; return NULL; }
void VL_UnlockSurface(SDL_Surface *s) { (void)s; }
void VL_MungePic(byte *s, unsigned w, unsigned h) { (void)s; (void)w; (void)h; }
void VL_MemToScreenScaledCoord(byte *s, int w, int h, int x, int y) { (void)s; (void)w; (void)h; (void)x; (void)y; }
void VL_MemToScreenScaledCoord(byte *s, int ow, int oh, int sx, int sy, int x, int y, int w, int h) { (void)s; (void)ow; (void)oh; (void)sx; (void)sy; (void)x; (void)y; (void)w; (void)h; }
void VL_LatchToScreenScaledCoord(SDL_Surface *s, int sx, int sy, int w, int h, int x, int y) { (void)s; (void)sx; (void)sy; (void)w; (void)h; (void)x; (void)y; }

/* ---------------------------------------------------------------- a level */

void CalcViewVariables(void);
void WallRefresh(void);
void DrawScaleds(void);
extern boolean fizzlein;

/* wl_draw.cpp's rays and things without their pixels: these were cut out of it (../engine.txt) */
void HitVertWall(void) {}
void HitHorizWall(void) {}
void HitHorizDoor(void) {}
void HitVertDoor(void) {}
void ScalePost(void) {}
void ScaleShape(int x, int shape, unsigned h, uint32_t flags) { (void)x; (void)shape; (void)h; (void)flags; }
void SimpleScaleShape(int x, int shape, unsigned h) { (void)x; (void)shape; (void)h; }
void DrawCrosshair(void) {}

void ThreeDRefresh(void)
{
    memset(spotvis, 0, sizeof spotvis);
    spotvis[player->tilex][player->tiley] = 1;
    CalcViewVariables();
    WallRefresh();
    DrawScaleds();
    wolfscreen_level();
    lean_shown(LEAN_LEVEL);
    if (fizzlein) { fizzlein = false; lasttimecount = GetTimeCount(); }
}
