/*
 * Doom's renderer without its pixels: in place of r_segs.c, r_plane.c, r_draw.c, v_video.c, f_wipe.c and i_video.c.
 * doomlines.c needs only what is visible: the wall pieces (drawsegs) and the sprites (vissprites). So a wall piece
 * gets its columns, its scales and its silhouette, as R_StoreWallRange does it, and nothing is painted: no
 * visplanes (87 KB), openings (40 KB), screen (64 KB) or light tables' use.
 * From Doom's source (id Software, Simon Howard's Chocolate Doom, doomgeneric): GPL-2.0-or-later.
 */
#include <stdlib.h>
#include <string.h>

#include "doomstat.h"
#include "f_wipe.h"
#include "i_video.h"
#include "r_local.h"
#include "r_sky.h"
#include "v_video.h"

/* ---------------------------------------------------------------- r_main.c
 * The original is compiled with these names of its own changed (in the build), so the linker drops them: the view is
 * always 320 wide, so the two tables between columns and angles are ready in the flash; no light tables (27 KB) */

#include "angles.h"             /* tools/angles.py */

#ifdef LITE_HOST
#define IN_FLASH
#else
#define IN_FLASH __attribute__((section(".flashdata.view")))
#endif
int viewangletox[FINEANGLES / 2] IN_FLASH = { VIEWANGLETOX };
angle_t xtoviewangle[SCREENWIDTH + 1] IN_FLASH = { XTOVIEWANGLE };
lighttable_t *scalelight[LIGHTLEVELS][MAXLIGHTSCALE] IN_FLASH = { { NULL } };    /* r_things.c takes a sprite's from it */
extern boolean setsizeneeded;

void R_ExecuteSetViewSize(void)
{
    setsizeneeded = false;
    detailshift = 0;
    viewwidth = scaledviewwidth = SCREENWIDTH;
    viewheight = SCREENHEIGHT;
    centerx = viewwidth / 2;
    centery = viewheight / 2;
    centerxfrac = projection = centerx << FRACBITS;
    centeryfrac = centery << FRACBITS;
    clipangle = xtoviewangle[0];
    pspritescale = pspriteiscale = FRACUNIT;
    R_InitBuffer(scaledviewwidth, viewheight);
}

void R_Init(void)
{
    R_InitData();
    R_SetViewSize(11, 0);
    R_InitSkyMap();
}

/* ---------------------------------------------------------------- r_segs.c */

boolean segtextured, markfloor, markceiling, maskedtexture;
angle_t rw_normalangle;
int rw_angle1, rw_x, rw_stopx;
fixed_t rw_distance;
lighttable_t **walllights;

/* A visible piece of the current seg, columns start to stop */
void R_StoreWallRange(int start, int stop)
{
    if (ds_p == &drawsegs[MAXDRAWSEGS]) return;
    sidedef = curline->sidedef;
    linedef = curline->linedef;
    linedef->flags |= ML_MAPPED;                /* for the automap */

    rw_normalangle = curline->angle + ANG90;
    angle_t offsetangle = abs((int)(rw_normalangle - rw_angle1));
    if (offsetangle > ANG90) offsetangle = ANG90;
    rw_distance = FixedMul(R_PointToDist(curline->v1->x, curline->v1->y), finesine[(ANG90 - offsetangle) >> ANGLETOFINESHIFT]);

    ds_p->x1 = start;
    ds_p->x2 = stop;
    ds_p->curline = curline;
    ds_p->scale1 = ds_p->scale2 = R_ScaleFromGlobalAngle(viewangle + xtoviewangle[start]);
    if (stop > start) ds_p->scale2 = R_ScaleFromGlobalAngle(viewangle + xtoviewangle[stop]);

    if (!backsector) {
        ds_p->silhouette = SIL_BOTH;
        ds_p->bsilheight = INT_MAX;
        ds_p->tsilheight = INT_MIN;
        ds_p++;
        return;
    }
    ds_p->silhouette = 0;
    if (frontsector->floorheight > backsector->floorheight) {
        ds_p->silhouette = SIL_BOTTOM;
        ds_p->bsilheight = frontsector->floorheight;
    } else if (backsector->floorheight > viewz) {
        ds_p->silhouette = SIL_BOTTOM;
        ds_p->bsilheight = INT_MAX;
    }
    if (frontsector->ceilingheight < backsector->ceilingheight) {
        ds_p->silhouette |= SIL_TOP;
        ds_p->tsilheight = frontsector->ceilingheight;
    } else if (backsector->ceilingheight < viewz) {
        ds_p->silhouette |= SIL_TOP;
        ds_p->tsilheight = INT_MIN;
    }
    if (backsector->ceilingheight <= frontsector->floorheight) {
        ds_p->bsilheight = INT_MAX;
        ds_p->silhouette |= SIL_BOTTOM;
    }
    if (backsector->floorheight >= frontsector->ceilingheight) {
        ds_p->tsilheight = INT_MIN;
        ds_p->silhouette |= SIL_TOP;
    }
    if (sidedef->midtexture) {                  /* a grating: what it leaves open clips the sprites, too */
        if (!(ds_p->silhouette & SIL_TOP)) ds_p->tsilheight = INT_MIN;
        if (!(ds_p->silhouette & SIL_BOTTOM)) ds_p->bsilheight = INT_MAX;
        ds_p->silhouette = SIL_BOTH;
    }
    ds_p++;
}

void R_RenderMaskedSegRange(drawseg_t *ds, int x1, int x2) { (void)ds; (void)x1; (void)x2; }

/* --------------------------------------------------------------- r_plane.c */

visplane_t *floorplane, *ceilingplane;
short floorclip[SCREENWIDTH], ceilingclip[SCREENWIDTH];     /* only r_things.c's pointers to them */
short *lastopening;
fixed_t yslope[SCREENHEIGHT], distscale[SCREENWIDTH];       /* only r_main.c's dropped functions want them */

void R_InitPlanes(void) {}
void R_ClearPlanes(void) {}
visplane_t *R_FindPlane(fixed_t height, int picnum, int lightlevel) { (void)height; (void)picnum; (void)lightlevel; return NULL; }
void R_DrawPlanes(void) {}
void R_DrawNothing(void) {}                                 /* R_DrawMasked in r_main.c, by the build */

/* ---------------------------------------------------------------- r_draw.c */

int viewwidth, scaledviewwidth, viewheight, viewwindowx, viewwindowy;
byte *viewimage;
lighttable_t *dc_colormap, *ds_colormap;
int dc_x, dc_yl, dc_yh, ds_y, ds_x1, ds_x2;
fixed_t dc_iscale, dc_texturemid, ds_xfrac, ds_yfrac, ds_xstep, ds_ystep;
byte *dc_source, *ds_source, *translationtables, *dc_translation;

void R_DrawColumn(void) {}
void R_DrawColumnLow(void) {}
void R_DrawFuzzColumn(void) {}
void R_DrawFuzzColumnLow(void) {}
void R_DrawTranslatedColumn(void) {}
void R_DrawTranslatedColumnLow(void) {}
void R_DrawSpan(void) {}
void R_DrawSpanLow(void) {}
void R_InitTranslationTables(void) {}
void R_FillBackScreen(void) {}
void R_DrawViewBorder(void) {}
void R_VideoErase(unsigned ofs, int count) { (void)ofs; (void)count; }
void R_InitBuffer(int width, int height)
{
    viewwindowx = (SCREENWIDTH - width) >> 1;
    viewwindowy = width == SCREENWIDTH ? 0 : (SCREENHEIGHT - 32 - height) >> 1;
}

/* --------------------------------------------------------------- v_video.c */

int dirtybox[4];
void *lite_no_malloc(int size, int tag, void *user) { (void)size; (void)tag; (void)user; return NULL; }   /* st_stuff.c's: the status bar's 10 KB */
void V_Init(void) {}
void V_CopyRect(int sx, int sy, byte *s, int w, int h, int dx, int dy) { (void)sx; (void)sy; (void)s; (void)w; (void)h; (void)dx; (void)dy; }
void V_DrawPatch(int x, int y, patch_t *p) { (void)x; (void)y; (void)p; }
void V_DrawPatchFlipped(int x, int y, patch_t *p) { (void)x; (void)y; (void)p; }
void V_DrawPatchDirect(int x, int y, patch_t *p) { (void)x; (void)y; (void)p; }
void V_DrawBlock(int x, int y, int w, int h, byte *s) { (void)x; (void)y; (void)w; (void)h; (void)s; }
void V_MarkRect(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
void V_DrawHorizLine(int x, int y, int w, int c) { (void)x; (void)y; (void)w; (void)c; }
void V_DrawVertLine(int x, int y, int h, int c) { (void)x; (void)y; (void)h; (void)c; }
void V_DrawFilledBox(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void V_DrawBox(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void V_UseBuffer(byte *b) { (void)b; }
void V_RestoreBuffer(void) {}
void V_ScreenShot(char *f) { (void)f; }
void V_DrawMouseSpeedBox(int speed) { (void)speed; }

/* ----------------------------------------------------- am_map.c, f_finale.c
 * Their drawing goes straight into the picture's memory: doomscreen.c and doommap.c draw these screens (the originals
 * are renamed in the build) */
void AM_Drawer(void) {}
void F_Drawer(void) {}

/* ---------------------------------------------------------------- f_wipe.c */

int wipe_StartScreen(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; return 0; }
int wipe_EndScreen(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; return 0; }
int wipe_ScreenWipe(int no, int x, int y, int w, int h, int t) { (void)no; (void)x; (void)y; (void)w; (void)h; (void)t; return 1; }

/* --------------------------------------------------------------- i_video.c */

byte *I_VideoBuffer;
boolean screensaver_mode, screenvisible = true;
float mouse_acceleration = 2.0f;
int mouse_threshold = 10, usegamma;
extern void I_InitInput(void);
extern void I_GetEvent(void);

void I_InitGraphics(void) { screenvisible = true; I_InitInput(); }
void I_ShutdownGraphics(void) {}
void I_GraphicsCheckCommandLine(void) {}
void I_StartFrame(void) {}
void I_StartTic(void) { I_GetEvent(); }
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) {}
void I_ReadScreen(byte *s) { (void)s; }
void I_SetPalette(byte *p) { (void)p; }
int I_GetPaletteIndex(int r, int g, int b) { (void)r; (void)g; (void)b; return 0; }
void I_BeginRead(void) {}
void I_EndRead(void) {}
void I_SetWindowTitle(char *t) { (void)t; }
void I_SetGrabMouseCallback(grabmouse_callback_t f) { (void)f; }
void I_EnableLoadingDisk(void) {}
void I_BindVideoVariables(void) {}
void I_DisplayFPSDots(boolean on) { (void)on; }
void I_CheckIsScreensaver(void) {}
