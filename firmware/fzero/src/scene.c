/* scene.h: as simulator/tools/f-zero/fz_play.c does it from LakeSnes, the tracks from the flash */
#include "scene.h"

#include <string.h>

#include "fzmenus.h"
#include "tracks.h"

bool scene_race(const struct console *c) { return fz_racing(c->ram); }

/* The track of now, in the RAM: a picture reads its points several times, and the flash is slow */
static const struct fz_track *track(const struct console *c)
{
	static struct fz_track now;
	static int has = -1;
	const int n = c->ram[0x53];

	if (n >= FZ_COURSES) return NULL;
	if (n != has) memcpy(&now, &fz_tracks[n], sizeof now);
	has = n;
	return &now;
}

int scene_draw(struct console *c, bool wide, struct fz_shape *out, int max)
{
	static const struct fz_track none;
	const struct fz_track *t = &none;

	if (fz_racing(c->ram) || fz_course(c->ram)) t = track(c);
	return fz_picture(t ? t : &none, c->ram, (const uint16_t *)(const void *)c->cg, c->frames, wide, out, max);
}
