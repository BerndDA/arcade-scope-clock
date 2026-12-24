/*
 * A tracker's song, whichever player it needs: the Amiga's .mod (mod.h) or FastTracker 2's, packed (xmc.h). Also what MOD
 * TUNES' picture shows of it.
 */
#pragma once

#include "mod.h"
#include "scope.h"
#include "xmc.h"

struct song {
	bool xm;
	union { struct mod mod; struct xmc xmc; };
};

bool song_load(struct song *s, const uint8_t *file, size_t size, uint32_t rate);
uint32_t song_length(struct song *s);     /* in samples */
void song_run(struct song *s, float *out, int n);
void song_picture(const struct song *s, struct scope_mod *p);   /* channels, row, rows, waves, cells */

static inline uint32_t song_played(const struct song *s) { return s->xm ? s->xmc.played : s->mod.played; }
static inline const char *song_title(const struct song *s) { return s->xm ? s->xmc.title : s->mod.title; }
static inline int song_channels(const struct song *s) { return s->xm ? s->xmc.channels : s->mod.channels; }
