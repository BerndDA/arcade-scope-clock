/* A C64 game's state from the server, see c64load.h */
#include "c64load.h"

#include <stdio.h>
#include <string.h>

#include "mode.h"
#include "roms.h"

static bool wrong;   /* what came isn't a state */

void c64_load_game(const char *name, unsigned parts)
{
	size_t max;
	uint8_t *to = mode_ram_rest(parts, &max);

	wrong = false;
	roms_load(ROM_C64, name, 0, to, (uint32_t)max, false);
}

const struct c64_state *c64_load_poll(uint32_t extra)
{
	uint32_t size;

	if (!roms_loaded()) return NULL;
	roms_all_here();
	const struct c64_state *s = (const struct c64_state *)(const void *)roms_file(&size);
	wrong = size < sizeof *s + 0x10000 + extra || memcmp(s->magic, "C64GAME2", 8);
	if (wrong) printf("games: not a C64's state of this version\n");
	return wrong ? NULL : s;
}

void c64_load_draw(struct scope_dl *dl, const char *title)
{
	char s[48];

	roms_hint(s, sizeof s);
	scope_text(dl, title, 0.0f, 0.12f, 0.12f);
	scope_text(dl, wrong ? "MAKE IT AGAIN" : s, 0.0f, -0.12f, 0.08f);
}
