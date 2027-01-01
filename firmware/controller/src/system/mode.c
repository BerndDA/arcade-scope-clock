/* The modes and their shared RAM, see mode.h */
#include "mode.h"
#include "spare.h"

#include <string.h>

#include "boulder.h"
#include "bubble.h"
#include "comics.h"
#include "crazy_scene.h"
#include "frogger.h"
#include "gameboy_scene.h"
#include "games.h"
#include "giana.h"
#include "hardware/sync.h"
#include "mod_tunes.h"
#include "snes_tunes.h"
#include "thrust.h"
#include "vectrex_scene.h"
#include "video.h"
#include "weather_scene.h"

static const struct mode *const modes[SCENE_COUNT] = {
	[SCENE_CORE_GUARD] = &core_guard_mode,
	[SCENE_RUNNER] = &runner_mode,
	[SCENE_RING_DIVER] = &ring_diver_mode,
	[SCENE_COMICS] = &comics_mode,
	[SCENE_KIWI] = &kiwi_mode,
	[SCENE_GIANA] = &giana_mode,
	[SCENE_BUBBLE] = &bubble_mode,
	[SCENE_FROGGER] = &frogger_mode,
	[SCENE_BOULDER] = &boulder_mode,
	[SCENE_THRUST] = &thrust_mode,
	[SCENE_VECTREX] = &vectrex_mode,
	[SCENE_GAMEBOY] = &gameboy_mode,
	[SCENE_VIDEO] = &video_mode,
	[SCENE_SNES] = &snes_tunes_mode,
	[SCENE_MOD] = &mod_tunes_mode,
	[SCENE_CRAZY] = &crazy_mode,
	[SCENE_WEATHER] = &weather_mode,
};

/* From link/modes.incl: where a part's variables are, and their initial values in the flash */
#define PART(n) extern uint8_t __mode_##n##_data[], __mode_##n##_load[], __mode_##n##_zero[], __mode_##n##_end[]
PART(c64);
PART(sprites);
PART(giana);
PART(bubble);
PART(frogger);
PART(boulder);
PART(vectrex);
PART(gameboy);
PART(video);
PART(radio);
PART(vice);
PART(tunes);
PART(runner);
PART(ring_diver);
PART(core_guard);
PART(spc);
PART(mod);
PART(crazy);
PART(remote);
PART(remote_buf);
extern uint8_t __modes_end[];

#define ROW(bit, n) {bit, __mode_##n##_data, __mode_##n##_load, __mode_##n##_zero, __mode_##n##_end}
static const struct mode_ram_part ram[] = {
	ROW(MODE_C64, c64),
	ROW(MODE_SPRITES, sprites),
	ROW(MODE_GIANA, giana),
	ROW(MODE_BUBBLE, bubble),
	ROW(MODE_FROGGER, frogger),
	ROW(MODE_BOULDER, boulder),
	ROW(MODE_VECTREX, vectrex),
	ROW(MODE_GAMEBOY, gameboy),
	ROW(MODE_VIDEO, video),
	ROW(MODE_RADIO, radio),
	ROW(MODE_VICE, vice),
	ROW(MODE_TUNES, tunes),
	ROW(MODE_RUNNER, runner),
	ROW(MODE_RING_DIVER, ring_diver),
	ROW(MODE_CORE_GUARD, core_guard),
	ROW(MODE_SPC, spc),
	ROW(MODE_MOD, mod),
	ROW(MODE_CRAZY, crazy),
	ROW(MODE_REMOTE, remote),
	ROW(MODE_REMOTE_BUF, remote_buf),
};

static const struct mode *now;

const struct mode *mode_of(enum scene s) { return (unsigned)s < SCENE_COUNT ? modes[s] : NULL; }
const struct mode *mode_now(void) { return now; }
bool mode_there(enum scene s) { return !mode_of(s) || !mode_of(s)->there || mode_of(s)->there(); }

void mode_ram(unsigned parts)
{
	for (unsigned i = 0; i < sizeof ram / sizeof ram[0]; i++) {
		if (!(parts & ram[i].part)) continue;
		memcpy(ram[i].data, ram[i].load, (size_t)(ram[i].zero - ram[i].data));
		memset(ram[i].zero, 0, (size_t)(ram[i].end - ram[i].zero));
	}
	__dsb();   /* there may be code among it (VECTREX's) */
	__isb();
}

void *mode_ram_rest(unsigned parts, size_t *size)
{
	uint8_t *at = ram[0].data;

	for (unsigned i = 0; i < sizeof ram / sizeof ram[0]; i++)
		if ((parts & ram[i].part) && ram[i].end > at) at = ram[i].end;
	*size = (size_t)(__modes_end - at);
	return at;
}

uint8_t *mode_ram_spare(const uint8_t *at, uint32_t size, uint32_t n)
{
	size_t left;
	uint8_t *const rest = mode_ram_rest(now ? now->parts : 0, &left);
	return spare_find(ram[0].data, rest, __modes_end, at, size, n);
}

void mode_ram_again(uint8_t *from, uint32_t n)
{
	if (now) spare_again(ram, (int)(sizeof ram / sizeof ram[0]), now->parts, from, n);
	__dsb();   /* as above */
	__isb();
}

uint8_t *mode_ram_list(void) { return __mode_remote_data; }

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
