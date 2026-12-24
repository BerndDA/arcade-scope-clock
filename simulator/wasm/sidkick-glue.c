/* The SIDKick pico as the SNES' sound chip for the viewer's page: its firmware's own player.c, slink.c and schip.c
 * (firmware/sidkick, firmware/common/snes); here only what its bus and its DAC are there. The page gives each write
 * when it is due, and takes 32 samples at a time, a millisecond. */
#include <emscripten/emscripten.h>
#include <string.h>

#include "player.h"

#define EXPORT EMSCRIPTEN_KEEPALIVE
#define RING 4096       /* as src/bus.c's */

static struct player player;
static uint8_t ram[0x10000];
static struct bus_write ring[RING];
static uint32_t put_at, got, played;
static int16_t out[2 * PLAYER_STEP];

static bool take(struct bus_write *w)
{
	if (got == put_at) return false;
	*w = ring[got++ % RING];
	return true;
}
static void put(uint32_t at, int16_t left, int16_t right)
{
	at %= PLAYER_STEP;
	out[2 * at] = left;
	out[2 * at + 1] = right;
}

EXPORT void start(void)
{
	put_at = got = played = 0;
	player_start(&player, ram, take, put, 0);
	/* (it is PLAYER_LEAD ahead from the start on: then each run makes 32) */
	enum slink_event e;
	player_run(&player, 0, 0, &e);
}
/* A write on the bus now: a time in samples taken since the start. The next run is at the end of its 32 samples, and
 * those now being taken were made at the last one: a millisecond more, or it would have come before them */
EXPORT void heard(uint32_t sample, uint32_t adr, uint32_t val)
{
	if (put_at - got == RING) got++;        /* the count in the address tells the chip */
	ring[put_at++ % RING] = (struct bus_write){(uint32_t)((uint64_t)(sample + PLAYER_STEP) * 1000 / 32), (uint8_t)adr, (uint8_t)val};
}
/* The next 32 samples, left and right in turn */
EXPORT int16_t *run(void)
{
	enum slink_event e;
	played += PLAYER_STEP;
	player_run(&player, (uint32_t)((uint64_t)played * 1000 / 32), played, &e);
	return out;
}
EXPORT uint32_t gaps(void) { return player.rx.gaps; }
EXPORT uint32_t writes(void) { return player.rx.writes; }
EXPORT uint32_t late(void) { return player.late; }
