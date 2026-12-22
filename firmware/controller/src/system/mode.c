/* The modes and their shared RAM, see mode.h */
#include "mode.h"

#include <string.h>

#include "boulder.h"
#include "bubble.h"
#include "frogger.h"
#include "giana.h"

static const struct mode *const modes[SCENE_COUNT] = {
	[SCENE_GIANA] = &giana_mode,
	[SCENE_BUBBLE] = &bubble_mode,
	[SCENE_FROGGER] = &frogger_mode,
	[SCENE_BOULDER] = &boulder_mode,
};

/* From link/modes.incl: where a part's variables are, and their initial values in the flash */
#define PART(n) extern uint8_t __mode_##n##_data[], __mode_##n##_load[], __mode_##n##_zero[], __mode_##n##_end[]
PART(sprites);
PART(giana);
PART(bubble);
PART(frogger);
PART(boulder);

#define ROW(bit, n) {bit, __mode_##n##_data, __mode_##n##_load, __mode_##n##_zero, __mode_##n##_end}
static const struct { unsigned part; uint8_t *data; const uint8_t *load; uint8_t *zero, *end; } ram[] = {
	ROW(MODE_SPRITES, sprites),
	ROW(MODE_GIANA, giana),
	ROW(MODE_BUBBLE, bubble),
	ROW(MODE_FROGGER, frogger),
	ROW(MODE_BOULDER, boulder),
};

static const struct mode *now;

const struct mode *mode_of(enum scene s) { return (unsigned)s < SCENE_COUNT ? modes[s] : NULL; }
const struct mode *mode_now(void) { return now; }

void mode_ram(unsigned parts)
{
	for (unsigned i = 0; i < sizeof ram / sizeof ram[0]; i++) {
		if (!(parts & ram[i].part)) continue;
		memcpy(ram[i].data, ram[i].load, (size_t)(ram[i].zero - ram[i].data));
		memset(ram[i].zero, 0, (size_t)(ram[i].end - ram[i].zero));
	}
}

void mode_enter(enum scene s, bool attract)
{
	now = mode_of(s);
	if (!now) return;
	mode_ram(now->parts);
	now->enter(attract);
}

void mode_leave(void)
{
	if (now) now->leave();
	now = NULL;
}
