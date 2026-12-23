/* What the menus are read from in the SNES' picture chip (LakeSnes' ppu.h), beside its video RAM: laid out by us, for smk_host's files */
#pragma once

#include <string.h>

#include "ppu.h"
#include "smkmenus.h"

static inline void smk_ppu(struct smk_ppu *p, const Ppu *u)
{
	memcpy(p->oam, u->oam, sizeof p->oam);
	memcpy(p->high, u->highOam, sizeof p->high);
	for (int i = 0; i < 4; i++) {
		const BgLayer *b = &u->bgLayer[i];
		p->bg[i].x = b->hScroll;
		p->bg[i].y = b->vScroll;
		p->bg[i].map = b->tilemapAdr;
		p->bg[i].tiles = b->tileAdr;
		p->bg[i].wide = b->tilemapWider;
		p->bg[i].high = b->tilemapHigher;
	}
	p->obj[0] = u->objTileAdr1;
	p->obj[1] = u->objTileAdr2;
	p->size = u->objSize;
	p->mode = u->mode;
	p->bright = u->forcedBlank ? 0 : u->brightness;
}
