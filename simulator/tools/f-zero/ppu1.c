#include "ppu.h"
#include "fz.h"

#include <string.h>

void lake_ppu_runLine(Ppu *ppu, int line);
struct fz_line fz_lines[240];

void ppu_runLine(Ppu *ppu, int line)
{
	lake_ppu_runLine(ppu, line);
	if (line < 0 || line >= 240) return;
	memcpy(fz_lines[line].m, ppu->m7matrix, sizeof fz_lines[line].m);
	fz_lines[line].mode = ppu->mode;
	fz_lines[line].bright = ppu->forcedBlank ? 0 : ppu->brightness;
}

void fz_ppu(struct fz_ppu *p, const Ppu *u)
{
	memset(p, 0, sizeof *p);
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
	p->mode = u->mode;
	p->bright = u->forcedBlank ? 0 : u->brightness;
}
