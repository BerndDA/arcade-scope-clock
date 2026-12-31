/* The volume and its bar, see volume.h */
#include "volume.h"

#include <stdio.h>

#include "notes.h"
#include "sid_bus.h"

#define SHOWN_MS 1500

static uint32_t until;
static bool shown;

void volume_turn(int clicks, uint32_t now_ms)
{
#ifdef SID_KICK
	const int was = sid_bus_volume();
	const int v = was + clicks;

	sid_bus_set_volume(v);
	if (sid_bus_volume() != was) {
		printf("volume %d of %d\n", sid_bus_volume(), SID_BUS_LOUDEST);
		notes_option(NOTE_VOLUME);
	}
	until = now_ms + SHOWN_MS;              /* at its end, too: it says why nothing changes */
	shown = true;
#else
	(void)clicks;
	(void)now_ms;
#endif
}

bool volume_shown(uint32_t now_ms)
{
	if (shown && (int32_t)(until - now_ms) <= 0) shown = false;
	return shown;
}

/* A frame, filled from the left: narrow enough for the round tube */
void volume_draw(struct scope_dl *dl)
{
	const float X = .38f, Y = -.86f, H = .035f, IN = .02f;
	const float to = -X + IN + (2 * X - 2 * IN) * (float)sid_bus_volume() / SID_BUS_LOUDEST;

	scope_line(dl, -X, Y - H, X, Y - H);
	scope_line(dl, X, Y - H, X, Y + H);
	scope_line(dl, X, Y + H, -X, Y + H);
	scope_line(dl, -X, Y + H, -X, Y - H);
	if (sid_bus_volume()) for (int i = -1; i <= 1; i++) scope_line(dl, -X + IN, Y + (float)i * .014f, to, Y + (float)i * .014f);
}
