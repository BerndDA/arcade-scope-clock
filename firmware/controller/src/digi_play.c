/*
 * @digi, see digi_play.h. As SID TUNES does it (tunes.c): the main loop works
 * 25 ms ahead and queues each write with its due time; the bus's alarm sends
 * it at its moment (sid_bus.c). The clip is 16 kHz; other rates take it
 * interpolated (linear).
 */
#include "digi_play.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "digi.h"   /* ../common/sound: the encoder and the level tables */
#include "pico/stdlib.h"
#include "sid_bus.h"
#include "sound.h"
#include "viewer.h"

#define PAL_HZ  985248
#define CLIP_HZ 16000
#define LEAD_US 25000     /* the samples queued ahead */
#define SETTLE_US 30000   /* after the setup: the envelopes at their sustain */
#define BEHIND_US 10000   /* further behind (a slow frame): skip ahead */

extern const int16_t digi_clip[];
extern const uint8_t digi_clip_end[];

static bool on;
static struct digi enc;
static uint32_t rate, t0, n, i;   /* samples out since t0 */
static uint32_t wdue;

bool digi_playing(void) { return on; }

static void write(uint8_t reg, uint8_t val)
{
	sid_bus_queue(wdue, reg, val);
	viewer_sid(wdue, reg, val, PAL_HZ);
}

static uint32_t due_of(uint32_t k) { return t0 + (uint32_t)((uint64_t)k * 1000000u / rate); }

void digi_stop(void)
{
	if (!on) return;
	on = false;
	sid_bus_flush();   /* due times never go back: the sounds start from an empty queue */
	viewer_sid_reset();
	sound_resume();
}

void digi_command(const char *args)
{
	if (on) {
		digi_stop();
		printf("digi: stopped\n");
		return;
	}
	const struct digi_chip *chip = &digi_sim6581;
	int khz = 32, order = -1;
	char buf[40];
	strncpy(buf, args, sizeof buf - 1);
	buf[sizeof buf - 1] = 0;
	for (char *t = strtok(buf, " "); t; t = strtok(NULL, " ")) {
		if (!strcmp(t, "6581")) chip = &digi_sim6581;
		else if (!strcmp(t, "8580")) chip = &digi_sim8580;
		else if (t[0] == 's' && t[1] >= '0' && t[1] <= '2' && !t[2]) order = t[1] - '0';
		else if (!strcmp(t, "16") || !strcmp(t, "22") || !strcmp(t, "32")) khz = atoi(t);
		else {
			printf("digi: [6581|8580] [16|22|32] [s0|s1|s2]\n");
			return;
		}
	}
	if (order < 0) order = khz == 16 ? 1 : 2;
	rate = khz == 22 ? 22050 : (uint32_t)khz * 1000;
	n = (uint32_t)((digi_clip_end - (const uint8_t *)digi_clip) / 2);

	sound_pause();
	sid_bus_flush();
	viewer_sid_reset();
	wdue = time_us_32();
	digi_setup(chip, write);
	digi_begin(&enc, chip, order);
	t0 = wdue + SETTLE_US;
	i = 0;
	on = true;
	printf("digi: %.1f s at %lu Hz, %s, %d levels, noise shaping %d (@digi stops)\n",
	       (double)((float)n / CLIP_HZ), (unsigned long)rate, chip->name, chip->n, order);
}

/* The clip at clip position p (16.16 fixed point), -1..1 */
static float clip_at(uint64_t p)
{
	uint32_t k = (uint32_t)(p >> 16);
	float f = (float)(p & 0xFFFF) * (1.0f / 65536.0f);
	float a = digi_clip[k], b = k + 1 < n ? digi_clip[k + 1] : 0.0f;
	return (a + (b - a) * f) * (1.0f / 32768.0f);
}

void digi_update(void)
{
	if (!on) return;
	uint32_t now = time_us_32(), until = now + LEAD_US;
	uint64_t step = ((uint64_t)CLIP_HZ << 16) / rate;   /* clip samples per sample, 16.16 */

	if ((int32_t)(now - due_of(i)) > BEHIND_US) {   /* behind: on from now, not a burst */
		uint32_t k = (uint32_t)((uint64_t)(now - t0) * rate / 1000000u);
		i = k > i ? k : i;
	}
	for (;; i++) {
		uint32_t due = due_of(i);
		if ((int32_t)(due - until) > 0) return;
		uint64_t p = (uint64_t)i * step;
		if ((p >> 16) >= n) {
			digi_stop();
			printf("digi: done\n");
			return;
		}
		wdue = due;
		write(0x18, digi_next(&enc, clip_at(p)));
	}
}
