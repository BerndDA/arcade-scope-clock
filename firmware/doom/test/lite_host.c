/* The lean engine on the Mac, for simulator/tools/doom's doom_host.c: GPL-2.0-or-later */
#include <stdio.h>
#include <stdlib.h>

#include "doomgeneric.h"
#include "m_argv.h"

#include "lite.h"

const uint8_t *lite_wad;
pixel_t *DG_ScreenBuffer;
void D_DoomMain(void);

void *lite_zone(int *size) { return malloc((size_t)(*size = 6 << 20)); }
void lite_fail(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }
void lite_quit(void) { exit(0); }

void doomgeneric_Create(int argc, char **argv)
{
    static uint8_t wad[4 << 20] __attribute__((aligned(4)));
    FILE *f = fopen(getenv("LITE_WAD"), "rb");

    if (!f || !fread(wad, 1, sizeof wad, f)) lite_fail("LITE_WAD=cutwad.py's file");
    fclose(f);
    lite_wad = wad;
    myargc = argc;
    myargv = argv;
    DG_ScreenBuffer = calloc(DOOMGENERIC_RESX * DOOMGENERIC_RESY, sizeof(pixel_t));
    DG_Init();
    D_DoomMain();
}
