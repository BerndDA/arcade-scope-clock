/*
 * Doom without a window, for still.js: doom_host OUT TIC[,TIC...] [x,y,degrees ...] -- <Doom's own arguments>
 * Runs the game a tic a frame (a demo, or a level with nobody at the keys) and writes at each tic, or for each place
 * the player is put at (after the first tic), or after the keys of "@..." (E Esc, N Enter, U D R arrows, else the
 * character): u32 tic, u32 shapes, u32 shapes wanted, u32 microseconds, the shapes
 * (20 bytes each) and Doom's own picture (640 x 400, 4 bytes a pixel: B G R 0). TIC "all": every tic, without the
 * pictures. GPL-2.0-or-later, as Doom.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "m_menu.h"
#include "p_local.h"
#include "r_local.h"

#include "doomlines.h"

extern boolean singletics;
static uint32_t now;
static boolean all;

void DG_Init(void) {}
void DG_DrawFrame(void) {}
void DG_SleepMs(uint32_t ms) { now += ms; }
uint32_t DG_GetTicksMs(void) { return ++now; }
static unsigned char press[64];
static int n_press, at_press;
int DG_GetKey(int *pressed, unsigned char *key)     /* down and up again, in the order given */
{
    if (at_press >= 2 * n_press) return 0;
    *pressed = !(at_press & 1);
    *key = press[at_press++ / 2];
    return 1;
}
void DG_SetWindowTitle(const char *t) { (void)t; }

static void write_out(FILE *f)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    struct timespec a, b;
    uint32_t h[4] = { (uint32_t)gametic };

    clock_gettime(CLOCK_MONOTONIC, &a);
    h[1] = (uint32_t)doomlines_frame(s, DOOMLINES_MAX);
    if ((int32_t)h[1] < 0) h[1] = 0;
    clock_gettime(CLOCK_MONOTONIC, &b);
    h[2] = (uint32_t)doomlines_wanted();
    h[3] = (uint32_t)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000);
    fwrite(h, sizeof h, 1, f);
    fwrite(s, sizeof s[0], h[1], f);
    if (!all) fwrite(DG_ScreenBuffer, 4, DOOMGENERIC_RESX * DOOMGENERIC_RESY, f);
}

int main(int argc, char **argv)
{
    int own = 1;
    FILE *f;

    while (own < argc && strcmp(argv[own], "--")) own++;
    if (own < 3 || own == argc || !(f = fopen(argv[1], "wb"))) {
        fprintf(stderr, "usage: doom_host OUT TIC[,TIC...] [x,y,degrees ...] -- ...\n");
        return 2;
    }
    argv[own] = argv[0];
    doomlines_wide = getenv("DOOMLINES_WIDE") != NULL;
    singletics = true;
    doomgeneric_Create(argc - own, argv + own);
    screenblocks = 11;                          /* the whole screen, no status bar */
    R_SetViewSize(screenblocks, 0);
    char *t = argv[2];
    all = !strcmp(t, "all");
    long next = strtol(t, &t, 10);
    for (;;) {
        doomgeneric_Tick();
        if (gametic < next || (gamestate != GS_LEVEL && argv[own - 1][0] != '@')) continue;
        if (own > 3) break;
        write_out(f);
        if (all) continue;
        if (*t != ',') break;
        next = strtol(t + 1, &t, 10);
    }
    for (int i = 3; i < own; i++) {
        float x, y, d;
        player_t *p = &players[consoleplayer];

        if (argv[i][0] == '@') {                    /* keys, each a letter: then the screen they lead to */
            for (n_press = at_press = 0; argv[i][n_press + 1] && n_press < 64; n_press++) {
                const char c = argv[i][n_press + 1];
                press[n_press] = c == 'E' ? KEY_ESCAPE : c == 'D' ? KEY_DOWNARROW : c == 'U' ? KEY_UPARROW : c == 'R' ? KEY_RIGHTARROW : c == 'N' ? KEY_ENTER : c == 'T' ? KEY_TAB : (unsigned char)c;
            }
            for (int k = 0; k < 2 * n_press + 4; k++) doomgeneric_Tick();
            write_out(f);
            continue;
        }
        if (sscanf(argv[i], "%f,%f,%f", &x, &y, &d) != 3) continue;
        P_TeleportMove(p->mo, (fixed_t)(x * 65536), (fixed_t)(y * 65536));
        p->mo->z = p->mo->floorz;
        p->mo->angle = (angle_t)(int64_t)(d / 360.0f * 4294967296.0f);
        p->viewheight = VIEWHEIGHT;
        p->deltaviewheight = p->mo->momx = p->mo->momy = 0;
        doomgeneric_Tick();
        doomgeneric_Tick();
        write_out(f);
    }
    fclose(f);
    return 0;
}
