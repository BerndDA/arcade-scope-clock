/* scene.h: as simulator/tools/mario-world/smw_play.c does it from LakeSnes, the backgrounds from the flash */
#include "scene.h"

extern const uint32_t smw_far_there[];

bool scene_level(const struct console *c) { return smw_in_level(c->ram); }

int scene_draw(struct console *c, bool wide, struct smw_shape *out, int max)
{
	smw_far_file = smw_far_there;
	return smw_picture(&(struct smw_src){c->rom, c->ram, (const uint16_t *)(const void *)c->vram, (const uint16_t *)(const void *)c->cg}, c->frames, wide, out, max);
}
