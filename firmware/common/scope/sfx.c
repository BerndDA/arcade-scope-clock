/*
 * The games' sound-effect queue. See game.h.
 */
#include "game.h"

static uint8_t queue[16];
static int head, count;

void scope_sfx(enum scope_sfx e)
{
	if (count < (int)sizeof queue) {
		queue[(head + count++) % sizeof queue] = (uint8_t)e;
	}
}

int scope_sfx_take(void)
{
	if (!count) {
		return -1;
	}
	int e = queue[head];
	head = (head + 1) % (int)sizeof queue;
	count--;
	return e;
}

const char *scope_sfx_name(int e)
{
	static const char *const N[SCOPE_SFX_COUNT] = {
		"start", "shot", "explode", "bigboom", "shield", "wave", "jump", "ring", "stomp", "spring",
		"die", "check", "clear", "squish", "trailer", "life", "crumble", "boss",
	};
	return e >= 0 && e < SCOPE_SFX_COUNT ? N[e] : "";
}
