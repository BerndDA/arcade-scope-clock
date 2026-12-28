/*
 * See saves.h. It is kept up to date in the place that outlasts a restart, so a crash of the game doesn't lose it;
 * a power cut before the clock has sent it does.
 */
#include "saves.h"

#include <stdio.h>
#include <string.h>

#include "carry.h"
#ifndef SAVES_NAME
#define SAVES_NAME (PICO_TARGET_NAME + sizeof "scope_" - 1)
#endif

#define SETTLE 60           /* frames */

static int unsettled;
static uint32_t seen, kept, writes;     /* seen, kept: sums of the game's memory */
static bool there;
static int mine;

void saves_begin(void)
{
	mine = carry_find(SAVES_NAME);
	there = mine >= 0;
	if (there) return;
	/* nothing from the clock: where one's own always was, else where nobody's is, or one that is stored already */
	for (int i = 0; i < CARRY_PLACES; i++) if (!strcmp(carry_old[i], SAVES_NAME)) { mine = i; return; }
	for (mine = CARRY_PLACES - 1; mine > 0; mine--) if (!carry_good(mine) || !(carry_at(mine)->flags & CARRY_NEW)) return;
}
/* Ours is there, from the clock or since */
static bool good(void) { return carry_find(SAVES_NAME) == mine; }

void saves_load(uint8_t sram[SAVE_BYTES])
{
	if (good()) memcpy(sram, carry_at(mine)->sram, SAVE_BYTES);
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
	carry_put(mine, SAVES_NAME, sram, (good() ? carry_at(mine)->flags : 0) | CARRY_NEW);
	writes++;
}

bool saves_done(void) { return seen == kept; }

void saves_stats(void)
{
	const bool is = good();
	printf("what it keeps: %s, kept %u times%s%s\n", there ? "from the clock" : "none from the clock", (unsigned)writes,
	       is && !(carry_at(mine)->flags & CARRY_KNOWN) ? ", the server not asked" : "", is && carry_at(mine)->flags & CARRY_NEW ? ", new" : "");
}
