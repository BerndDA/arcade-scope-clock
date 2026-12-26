/*
 * The clock's own sounds, see sound.h. The driver's writes are due at once:
 * an effect starts in the frame whose update asked for it.
 */
#include "sound.h"

#include <math.h>

#include "game.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "sid_driver.h"
#include "viewer.h"

#define PAL_HZ 985248   /* the driver's notes are for a PAL C64's clock */

static bool paused;
static int music = -1;   /* the tune that plays (SD_TUNE_*), or -1 */
static int last_chime = -1;

static void write(uint8_t reg, uint8_t val)
{
	uint32_t now = time_us_32();

	sid_bus_queue(now, reg, val);
	viewer_sid(now, reg, val, PAL_HZ);
}

void sound_init(void)
{
	sid_bus_model(settings.sid8580);   /* the SIDKick: the menu's chip */
	sd_init(write);
	write(0x18, 0x0F);   /* volume: the effects don't set it */
}

void sound_pause(void)
{
	paused = true;
	music = -1;
	sd_clear();
}

void sound_resume(void)
{
	paused = false;
	sd_clear();
	write(0x18, 0x0F);
}

void sound_note(int voice, int note)
{
	const uint8_t r = (uint8_t)(7 * voice);

	write(r + 4, 0x10);     /* a triangle; the last note's end */
	if (!note) return;
	const uint32_t f = (uint32_t)(440.0f * powf(2.0f, (float)(note - 69) / 12.0f) * (16777216.0f / (float)PAL_HZ));
	write(r + 0, (uint8_t)f);
	write(r + 1, (uint8_t)(f >> 8));
	write(r + 5, 0x18);
	write(r + 6, 0xA9);
	write(0x17, 0x00);
	write(0x18, 0x0F);
	write(r + 4, 0x11);
}

void sound_stop(void)
{
	while (scope_sfx_take() >= 0) {}
	if (!paused) sd_stop();
}

void sound_frame(bool runner, bool trailer, const struct scope_time *t)
{
	if (paused) {
		while (scope_sfx_take() >= 0) {}
		return;
	}
	sd_chip(settings.sid8580);   /* the menu may have changed it (AUTO: a 6581 for these) */
	sid_bus_model(settings.sid8580);
	for (int e; (e = scope_sfx_take()) >= 0;) sd_sfx(e);   /* the same numbers as enum sd_sfx */

	/* The level's music while a game of BEAM RUNNER runs, not in attract mode or after it */
	int st = runner ? runner_state() : RUNNER_ATTRACT;
	int want = st != RUNNER_ATTRACT && st != RUNNER_OVER ? runner_tune() : -1;
	if (want != music) {
		music = want;
		if (want >= 0) sd_music(want);
		else sd_stop_music();
	}

	/* The quarters, and the full hour with its strokes (the trailer swallows one: it has all three voices) */
	if (t->set && t->min % 15 == 0 && t->sec == 0) {
		int key = t->hour * 60 + t->min;
		if (key != last_chime) {
			last_chime = key;
			if (trailer) {
				sd_tick();
				return;
			}
			int kind = t->min == 0 ? SD_CHIME_HOUR : t->min == 15 ? SD_CHIME_Q1 : t->min == 30 ? SD_CHIME_Q2 : SD_CHIME_Q3;
			sd_chime(kind, t->hour % 12 ? t->hour % 12 : 12);
		}
	}
	sd_tick();
}
