/*
 * The best times, see saves.h. They are kept up to date in the place that outlasts a restart, so a crash of the game
 * doesn't lose them; a power cut before the clock has sent them does.
 */
#include "saves.h"

#include <stdio.h>
#include <string.h>

#include "carry.h"

#define SETTLE 60           /* frames */

static int unsettled;
static uint32_t seen, kept, writes;     /* seen, kept: sums of the game's memory */
static bool there;

void saves_begin(void) { there = carry_good(); }

void saves_load(uint8_t sram[SAVE_BYTES])
{
	if (carry_good()) memcpy(sram, carry_at()->sram, SAVE_BYTES);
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
	carry_put(sram, (carry_good() ? carry_at()->flags : 0) | CARRY_NEW);
	writes++;
}

bool saves_done(void) { return seen == kept; }

void saves_stats(void)
{
	const bool good = carry_good();
	printf("best times: %s, kept %u times%s%s\n", there ? "from the clock" : "none from the clock", (unsigned)writes,
	       good && !(carry_at()->flags & CARRY_KNOWN) ? ", the server not asked" : "", good && carry_at()->flags & CARRY_NEW ? ", new" : "");
}
