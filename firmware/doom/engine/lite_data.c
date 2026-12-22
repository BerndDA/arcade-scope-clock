/*
 * Doom's data, read in place: instead of r_data.c, w_wad.c and w_file*.c. The WAD lies in the flash, cut and with
 * its directory ready (tools/cutwad.py), so a lump is a pointer and nothing is cached. Textures keep only what the
 * game and doomlines.c ask for: width, height, name, and a column's pixels (the switches' panels), put together when
 * asked. r_data.c's tables of every column of every texture took 70 KB.
 * From Doom's source (id Software, Simon Howard's Chocolate Doom, doomgeneric): GPL-2.0-or-later.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomstat.h"
#include "i_swap.h"
#include "i_system.h"
#include "r_local.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lite.h"

/* ----------------------------------------------------------------- w_wad.c */

lumpinfo_t *lumpinfo;
unsigned int numlumps;
static const byte *wad;                         /* cutwad.py's file: header, directory, lumps */
static const uint16_t *buckets;
static const uint16_t *chain;

typedef struct { char magic[8]; uint32_t lumps, buckets, dir, hash, chain, size; } head_t;
#ifndef LITE_HOST
/* The directory in the flash is lumpinfo itself, as this compiler lays it out */
_Static_assert(sizeof(lumpinfo_t) == 28 && __builtin_offsetof(lumpinfo_t, position) == 12 && __builtin_offsetof(lumpinfo_t, size) == 16, "cutwad.py's directory");
#endif

unsigned int W_LumpNameHash(const char *s)
{
    unsigned int h = 5381;

    for (int i = 0; i < 8 && s[i]; i++) h = ((h << 5) ^ h) ^ (unsigned)toupper((int)s[i]);
    return h;
}

wad_file_t *W_AddFile(char *name)
{
    static wad_file_t file;
    const head_t *h = (const head_t *)lite_wad;

    if (wad || strcasecmp(name + strlen(name) - 3, "wad")) return NULL;     /* only the one ("demo1.lmp" is a lump) */
    if (memcmp(h->magic, "DOOMCUT1", 8)) I_Error("no WAD in the flash: make wad");
    wad = lite_wad;
    numlumps = h->lumps;
    buckets = (const uint16_t *)(wad + h->hash);
    chain = (const uint16_t *)(wad + h->chain);
#ifdef LITE_HOST                                /* 64 bits: another layout */
    lumpinfo = calloc(numlumps, sizeof *lumpinfo);
    for (unsigned i = 0; i < numlumps; i++) {
        const byte *d = wad + h->dir + 28 * i;

        memcpy(lumpinfo[i].name, d, 8);
        memcpy(&lumpinfo[i].position, d + 12, 4);
        memcpy(&lumpinfo[i].size, d + 16, 4);
    }
#else
    lumpinfo = (lumpinfo_t *)(wad + h->dir);
#endif
    file.length = h->size;
    return &file;
}

int W_CheckNumForName(char *name)
{
    const uint32_t n = ((const head_t *)wad)->buckets;

    for (unsigned i = buckets[W_LumpNameHash(name) % n]; i != 0xffff; i = chain[i])
        if (!strncasecmp(lumpinfo[i].name, name, 8)) return (int)i;
    return -1;
}

int W_GetNumForName(char *name)
{
    const int i = W_CheckNumForName(name);

    if (i < 0) I_Error("W_GetNumForName: %.8s not found!", name);
    return i;
}

int W_LumpLength(unsigned int lump)
{
    if (lump >= numlumps) I_Error("W_LumpLength: %i >= numlumps", lump);
    return lumpinfo[lump].size;
}

void *W_CacheLumpNum(int lump, int tag)
{
    (void)tag;
    if ((unsigned)lump >= numlumps) I_Error("W_CacheLumpNum: %i >= numlumps", lump);
    return (void *)(wad + lumpinfo[lump].position);
}

void W_ReadLump(unsigned int lump, void *dest) { memcpy(dest, W_CacheLumpNum((int)lump, 0), (size_t)W_LumpLength(lump)); }
void *W_CacheLumpName(char *name, int tag) { return W_CacheLumpNum(W_GetNumForName(name), tag); }
void W_ReleaseLumpNum(int lump) { (void)lump; }
void W_ReleaseLumpName(char *name) { (void)name; }
void W_GenerateHashTable(void) {}
void W_CheckCorrectIWAD(GameMission_t mission) { (void)mission; }

/* ---------------------------------------------------------------- r_data.c */

typedef struct { short originx, originy, patch, stepdir, colormap; } PACKEDATTR mappatch_t;
typedef struct { char name[8]; int masked; short width, height; int obsolete; short patchcount; mappatch_t patches[1]; } PACKEDATTR maptexture_t;

int firstflat, lastflat, numflats, firstspritelump, lastspritelump, numspritelumps, numtextures;
int *texturewidthmask, *flattranslation, *texturetranslation;
fixed_t *textureheight, *spritewidth, *spriteoffset, *spritetopoffset;
lighttable_t *colormaps;
static const int *texture1;                     /* the lump: a count, then where each texture is */
static const char *pnames;
static short *texture_next, *texture_bucket;

static const maptexture_t *texture(int i) { return (const maptexture_t *)((const byte *)texture1 + texture1[1 + i]); }

void R_InitData(void)
{
    firstflat = W_GetNumForName("F_START") + 1;
    lastflat = W_GetNumForName("F_END") - 1;
    numflats = lastflat - firstflat + 1;
    flattranslation = Z_Malloc((numflats + 1) * (int)sizeof(int), PU_STATIC, 0);
    for (int i = 0; i < numflats; i++) flattranslation[i] = i;

    firstspritelump = W_GetNumForName("S_START") + 1;
    lastspritelump = W_GetNumForName("S_END") - 1;
    numspritelumps = lastspritelump - firstspritelump + 1;
    spritewidth = Z_Malloc(numspritelumps * (int)sizeof(fixed_t), PU_STATIC, 0);
    spriteoffset = Z_Malloc(numspritelumps * (int)sizeof(fixed_t), PU_STATIC, 0);
    spritetopoffset = Z_Malloc(numspritelumps * (int)sizeof(fixed_t), PU_STATIC, 0);
    for (int i = 0; i < numspritelumps; i++) {
        const patch_t *p = W_CacheLumpNum(firstspritelump + i, PU_CACHE);

        spritewidth[i] = SHORT(p->width) << FRACBITS;
        spriteoffset[i] = SHORT(p->leftoffset) << FRACBITS;
        spritetopoffset[i] = SHORT(p->topoffset) << FRACBITS;
    }

    texture1 = W_CacheLumpName("TEXTURE1", PU_STATIC);      /* (TEXTURE2: only in the bought game) */
    pnames = (const char *)W_CacheLumpName("PNAMES", PU_STATIC) + 4;
    numtextures = texture1[0];
    texturewidthmask = Z_Malloc(numtextures * (int)sizeof(int), PU_STATIC, 0);
    textureheight = Z_Malloc(numtextures * (int)sizeof(fixed_t), PU_STATIC, 0);
    texturetranslation = Z_Malloc((numtextures + 1) * (int)sizeof(int), PU_STATIC, 0);
    texture_next = Z_Malloc(numtextures * (int)sizeof(short), PU_STATIC, 0);
    texture_bucket = Z_Malloc(numtextures * (int)sizeof(short), PU_STATIC, 0);
    memset(texture_bucket, 0xff, (size_t)numtextures * sizeof(short));
    for (int i = numtextures - 1; i >= 0; i--) {            /* from the end: of two of a name the first is found */
        const maptexture_t *t = texture(i);
        const unsigned h = W_LumpNameHash(t->name) % (unsigned)numtextures;
        int j = 1;

        while (j * 2 <= t->width) j <<= 1;
        texturewidthmask[i] = j - 1;
        textureheight[i] = t->height << FRACBITS;
        texturetranslation[i] = i;
        texture_next[i] = texture_bucket[h];
        texture_bucket[h] = (short)i;
    }
    colormaps = W_CacheLumpName("COLORMAP", PU_STATIC);
}

int R_FlatNumForName(char *name)
{
    const int i = W_CheckNumForName(name);

    if (i < 0) I_Error("R_FlatNumForName: %.8s not found", name);
    return i - firstflat;
}

int R_CheckTextureNumForName(char *name)
{
    if (name[0] == '-') return 0;               /* no texture */
    for (int i = texture_bucket[W_LumpNameHash(name) % (unsigned)numtextures]; i >= 0; i = texture_next[i])
        if (!strncasecmp(texture(i)->name, name, 8)) return i;
    return -1;
}

int R_TextureNumForName(char *name)
{
    const int i = R_CheckTextureNumForName(name);

    if (i < 0) I_Error("R_TextureNumForName: %.8s not found", name);
    return i;
}

/* A column of a texture. Of several patches: put together in one buffer, so only until the next call. Of a single
   one: its first post, straight from the patch, as in Doom */
byte *R_GetColumn(int tex, int col)
{
    static byte buf[256];
    const maptexture_t *t = texture(tex);
    int n = 0;
    const column_t *only = NULL;

    col &= texturewidthmask[tex];
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < t->patchcount; i++) {
            const mappatch_t *m = &t->patches[i];
            char name[9] = { 0 };
            const int x = col - m->originx;

            memcpy(name, pnames + 8 * m->patch, 8);
            const patch_t *p = W_CacheLumpName(name, PU_CACHE);
            if (x < 0 || x >= SHORT(p->width)) continue;
            const column_t *c = (const column_t *)((const byte *)p + LONG(p->columnofs[x]));
            if (!pass) { n++; only = c; continue; }
            for (; c->topdelta != 0xff; c = (const column_t *)((const byte *)c + c->length + 4)) {
                int at = m->originy + c->topdelta, len = c->length;

                if (at < 0) { len += at; at = 0; }              /* (the pixels from the post's start: Doom's own bug) */
                if (at + len > t->height) len = t->height - at;
                if (len > 0) memcpy(buf + at, (const byte *)c + 3, (size_t)len);
            }
        }
        if (n == 1) return (byte *)only + 3;
        if (!pass) memset(buf, 0, sizeof buf);
    }
    return buf;
}

void R_PrecacheLevel(void) {}
