/*
 * The best times, see saves.h. They are kept up to date in the place that outlasts a restart, so a crash of the game
 * doesn't lose them; a power cut before the clock has sent them does.
 */
#include "saves.h"

#include <stdio.h>
#include <string.h>

#include "carry.h"
#ifndef SAVES_GAME      /* F-Zero (../../fzero) builds this, too */
#define SAVES_GAME CARRY_KART
#endif

#define SETTLE 60           /* frames */

static int unsettled;
static uint32_t seen, kept, writes;     /* seen, kept: sums of the game's memory */
static bool there;

void saves_begin(void) { there = carry_good(SAVES_GAME); }

void saves_load(uint8_t sram[SAVE_BYTES])
{
	if (carry_good(SAVES_GAME)) memcpy(sram, carry_at(SAVES_GAME)->sram, SAVE_BYTES);
	else memset(sram, 0, SAVE_BYTES);
	seen = kept = carry_sum(sram, SAVE_BYTES);
	unsettled = 0;
}

void saves_frame(const uint8_t sram[SAVE_BYTES])
{
	static uint32_t n;
	/* the sum takes 0.1 ms: ten times a second are enough */
	if (++n % 6) return;
	const uint32_t is = carry_sum(sram, SAVE_BYTES);
	if (is != seen) { seen = is; unsettled = SETTLE; return; }
	if (is == kept || (unsettled -= 6) > 0) return;
	kept = is;
	carry_put(SAVES_GAME, sram, (carry_good(SAVES_GAME) ? carry_at(SAVES_GAME)->flags : 0) | CARRY_NEW);
	writes++;
}

bool saves_done(void) { return seen == kept; }

void saves_stats(void)
{
	const bool good = carry_good(SAVES_GAME);
	printf("the cartridge's memory: %s, kept %u times%s%s\n", there ? "from the clock" : "none from the clock", (unsigned)writes,
	       good && !(carry_at(SAVES_GAME)->flags & CARRY_KNOWN) ? ", the server not asked" : "", good && carry_at(SAVES_GAME)->flags & CARRY_NEW ? ", new" : "");
}
