/* scene.h: as simulator/tools/mario-kart/smk_play.c does it from LakeSnes, the tracks from the flash */
#include "scene.h"

#include <string.h>

#include "smk.h"
#include "smkmenus.h"
#include "tracks.h"

static struct smk_ppu ppu;
static uint8_t screen;
static unsigned t;
static bool camera, race;
static uint32_t cameras;

static void read_ppu(const struct console *c)
{
	memcpy(ppu.oam, c->oam, sizeof ppu.oam);
	memcpy(ppu.high, c->oam + 512, sizeof ppu.high);
	for (int i = 0; i < 4; i++) ppu.bg[i].map = (uint16_t)((c->ppu[0x07 + i] & 0xFC) << 8);
	ppu.obj[0] = (uint16_t)((c->ppu[0x01] & 7) << 13);
	ppu.mode = c->ppu[0x05] & 7;
	ppu.bright = c->ppu[0x00] & 0x80 ? 0 : c->ppu[0x00] & 15;
}

void scene_frame(struct console *c)
{
	const uint32_t n = smk_dsp()->cameras;
	const bool moved = n != cameras;

	cameras = n;
	if (c->ram[0x36] != screen) { camera = false; screen = c->ram[0x36]; t = 0; }
	t++;
	camera |= moved;
	race = smk_is_race(c->ram) && camera;   /* (its mode 7 comes by HDMA, which our console leaves out) */
	if (screen == 4) { read_ppu(c); smk_learn(c->ram, (const uint16_t *)(const void *)c->vram, &ppu); }
}
bool scene_race(void) { return race; }

/* The track of now, in the RAM: a picture reads its points several times, and the flash is slow */
static const struct smk_track *track(const struct console *c)
{
	static struct smk_track now;
	static int has = -1;
	const int n = c->ram[0x124];

	if (n >= KART_TRACKS) return NULL;
	if (n != has) memcpy(&now, &kart_tracks[n], sizeof now);
	has = n;
	return &now;
}

int scene_draw(struct console *c, bool wide, struct smk_shape *out, int max)
{
	const uint8_t *const ram = c->ram;
	const uint16_t *const vram = (const uint16_t *)(const void *)c->vram;
	const struct smk_track *const now = track(c);

	read_ppu(c);
	if (!race || !now) return smk_menu(ram, &ppu, vram, now, t, wide, out, max);
	const struct smk_dsp *d = smk_dsp();
	const struct smk_camera *cam = &d->camera[(d->cameras - 1) % SMK_CAMERAS];   /* the lower half's */
	struct smk_view v;
	struct smk_kart k[SMK_KARTS];
	struct smk_status st;
	smk_look(&v, cam->in);
	const int nk = smk_karts(k, ram, cam->in);
	smk_status(&st, k, ram);
	smk_live(ram + 0x10000, ram + 0xB00);
	smk_over(ram, &ppu, vram, t, wide);
	return smk_over_end(out, smk_draw(now, &v, k, nk, &st, wide, out, max), max);
}
