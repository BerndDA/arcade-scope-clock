/*
 * A level, most of it read in place in the flash: instead of p_setup.c's P_SetupLevel, on the Pico only (the Mac's
 * test keeps the original, so the two can be compared). Corners, wall pieces, the BSP and the block map never
 * change: tools/cutwad.py lays them out as the engine has them in memory. Lines, sides and sectors do, so they are
 * loaded by p_setup.c's own functions, into a place whose address the flash's pointers know.
 * From Doom's source (id Software, Simon Howard's Chocolate Doom, doomgeneric): GPL-2.0-or-later.
 */
#ifndef LITE_HOST
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "doomstat.h"
#include "g_game.h"
#include "i_system.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_local.h"
#include "s_sound.h"
#include "w_wad.h"
#include "z_zone.h"

#include "doomtrace.h"
#include "lite.h"

_Static_assert(sizeof(vertex_t) == 8 && sizeof(seg_t) == 32 && sizeof(subsector_t) == 8 && sizeof(node_t) == 52
               && sizeof(line_t) == 64 && sizeof(side_t) == 20 && sizeof(sector_t) == 88, "cutwad.py's layouts");

/* Room for the largest, E1M6 (cutwad.py checks all). First in RAM's variables of ours, but any address does */
uint32_t lite_pool[LITE_POOL / 4] __attribute__((aligned(8)));
static uint32_t used;
static const lite_level_t *level;

/* p_setup.c's Z_Malloc (in the build): its lines, sides and sectors */
void *lite_level_malloc(int size, int tag, void *user)
{
    uint8_t *p = (uint8_t *)lite_pool + used;

    (void)tag; (void)user;
    used += (uint32_t)(size + 3) & ~3u;
    if (used > sizeof lite_pool) I_Error("the level needs %u bytes of %u", (unsigned)used, (unsigned)sizeof lite_pool);
    return p;
}

extern int numvertexes, numsegs, numsubsectors, numnodes;
extern mapthing_t deathmatchstarts[], *deathmatch_p;
extern int bodyqueslot;
extern boolean precache;
void P_LoadSectors(int lump);
void P_LoadSideDefs(int lump);
void P_LoadLineDefs(int lump);
void P_LoadThings(int lump);
void P_SpawnSpecials(void);
extern short *blockmaplump;

void doomlines_links(const uint16_t **first, const uint16_t **link)
{
    *first = (const uint16_t *)((const uint8_t *)level + level->at_first);
    *link = (const uint16_t *)((const uint8_t *)level + level->at_link);
}

void P_SetupLevel(int episode, int map, int playermask, skill_t skill)
{
    char name[9];

    (void)playermask; (void)skill;
    totalkills = totalitems = totalsecret = wminfo.maxfrags = 0;
    wminfo.partime = 180;
    for (int i = 0; i < MAXPLAYERS; i++) players[i].killcount = players[i].secretcount = players[i].itemcount = 0;
    players[consoleplayer].viewz = 1;
    S_Start();
    Z_FreeTags(PU_LEVEL, PU_PURGELEVEL - 1);
    P_InitThinkers();

    snprintf(name, sizeof name, "E%dM%d", episode, map);
    const int lump = W_GetNumForName(name);
    const lite_level_t *l = level = W_CacheLumpNum(lump, PU_STATIC);
    if (W_LumpLength((unsigned)lump) < (int)sizeof *l || l->magic != LITE_LEVEL || l->pool != (uint32_t)lite_pool)
        I_Error("the WAD in the flash is another build's");
    leveltime = 0;

#define PART(type, at) ((type *)((uintptr_t)l + l->at))
    numvertexes = (int)l->vertexes;         vertexes = PART(vertex_t, at_vertexes);
    numsegs = (int)l->segs;                 segs = PART(seg_t, at_segs);
    numsubsectors = (int)l->subsectors;     subsectors = PART(subsector_t, at_subsectors);
    numnodes = (int)l->nodes;               nodes = PART(node_t, at_nodes);
    used = 0;                               /* in cutwad.py's order */
    P_LoadSectors(lump + ML_SECTORS);
    P_LoadSideDefs(lump + ML_SIDEDEFS);
    P_LoadLineDefs(lump + ML_LINEDEFS);
    const lite_sector_t *t = PART(const lite_sector_t, at_sectors);
    for (int i = 0; i < numsectors; i++, t++) {
        sector_t *s = &sectors[i];

        s->linecount = t->n;
        s->lines = (struct line_s **)t->lines;
        s->soundorg.x = t->x;
        s->soundorg.y = t->y;
        memcpy(s->blockbox, t->box, sizeof s->blockbox);
    }

    blockmaplump = W_CacheLumpNum(lump + ML_BLOCKMAP, PU_STATIC);
    blockmap = blockmaplump + 4;
    bmaporgx = blockmaplump[0] << FRACBITS;
    bmaporgy = blockmaplump[1] << FRACBITS;
    bmapwidth = blockmaplump[2];
    bmapheight = blockmaplump[3];
    const int size = (int)sizeof *blocklinks * bmapwidth * bmapheight;
    blocklinks = Z_Malloc(size, PU_LEVEL, 0);
    memset(blocklinks, 0, (size_t)size);
    if (W_LumpLength((unsigned)lump + ML_REJECT) < (numsectors * numsectors + 7) / 8) I_Error("%s: REJECT is too short", name);
    rejectmatrix = W_CacheLumpNum(lump + ML_REJECT, PU_LEVEL);

    bodyqueslot = 0;
    deathmatch_p = deathmatchstarts;
    P_LoadThings(lump + ML_THINGS);
    iquehead = iquetail = 0;
    P_SpawnSpecials();
}

/* The sprites' and switches' polylines (doomtrace.h): traced on the Mac, the sprites in place of their pictures */
const uint8_t *doomtrace_sprite(int k) { return W_CacheLumpNum(firstspritelump + k, PU_CACHE); }
const uint8_t *doomtrace_panel(int tex)
{
    static const uint8_t *p;

    if (!p) p = W_CacheLumpName("PANELS", PU_STATIC);
    const uint32_t at = ((const uint32_t *)p)[tex];
    return at ? p + at : NULL;
}
#endif
