/* See thrust_game.h */
#include "thrust_game.h"

#include <string.h>

#include "thrust_mem.h"

enum { KEY_RETURN = 0x01, KEY_A = 0x0a, KEY_S = 0x0d, KEY_SHIFT = 0x0f, KEY_SPACE = 0x3c };

#define START_FRAMES 150

static uint8_t *mem;
static int starting;     /* space is held on: the title looks at it only now and then */

bool thrust_game_start(const struct c64_state *st, void (*line)(int line))
{
	mem = c64_reset();
	starting = 0;
	memcpy(mem, st + 1, 65536);
	c64_on_line(line);
	c64_game_ground();
	return c64_game_start(st);
}

bool thrust_game_title(void) { return mem[TH_DEMO] != 0; }
const uint8_t *thrust_game_ram(void) { return mem; }

bool thrust_game_frame(struct thrust_keys k)
{
	if (!thrust_game_title()) starting = 0;
	else if (k.start) starting = START_FRAMES;
	else if (starting) starting--;
	c64_key_down(KEY_A, k.left && !k.right);
	c64_key_down(KEY_S, k.right && !k.left);
	c64_key_down(KEY_SHIFT, k.thrust);
	c64_key_down(KEY_RETURN, k.fire);
	c64_key_down(KEY_SPACE, k.shield || starting);
	return c64_game_frame(0);
}
