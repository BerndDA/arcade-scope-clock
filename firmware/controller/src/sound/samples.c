/* See samples.h */
#include "samples.h"

#include <stdio.h>

#include "boot.h"
#include "hardware/irq.h"
#include "pico/stdlib.h"
#include "sfile.h"
#include "sid_bus.h"

#define LEAD_US 15000           /* mixed ahead */
#define AGAIN_US 500000         /* it is told the rate again: whatever happened to it, it goes on */
#define DEAF_US 1500000         /* it doesn't say that it takes samples */

static samples_mix mix;
static uint32_t rate;
static uint32_t due, part;      /* the next sample's time, and 1/rate us of it */
static bool on, muted;
static enum { FINE_STARTS, FINE, OLD_STARTS, OLD } way;
static uint32_t told, heard;
static int err;                 /* what the last one lacked, to the next: quiet sounds stay smooth */
static struct { uint32_t most, sum, since; } work;

static void tell(uint32_t now)
{
	uint8_t b[32];
	const struct sfile_ask a = {.dac = true, .from = sfile_sounds(0, 0, 0) | rate};
	const uint32_t n = sfile_request(b, &a);

	if ((int32_t)(due - now) < 0) due = now;
	for (uint32_t k = 0; k < n; k++) sid_bus_queue(due, (uint8_t)(SID_BUS_CMD | (k ? SFILE_MORE : SFILE_BEGIN)), b[k]);
	sid_bus_queue(due, SID_BUS_CMD | 0x1B, 0);      /* (should it not have heard it: nothing half told) */
	told = now;
}

/* May samples go out? */
static bool goes(uint32_t now)
{
	struct sback b;

	if (way == OLD) return true;
	if (!sid_bus_up()) return false;
	if (way == OLD_STARTS) {
		sid_bus_queue(now, SID_BUS_CMD | 0x1F, 0xFC);   /* its DAC mode: $D418 is the sample */
		sid_bus_queue(now, 0x18, 128);
		way = OLD;
		return true;
	}
	if (way == FINE_STARTS || now - told > AGAIN_US) tell(now);
	if (way == FINE_STARTS) heard = now;
	way = FINE;
	if (sid_bus_back(&b) && b.dac) heard = now;
	if (now - heard < DEAF_US) return true;
	way = OLD_STARTS;
	sid_bus_snes(false);
	return false;
}

static void send(int x)
{
	if (muted) x = 0;
	if (way == OLD) {
		const int v = (x * sid_bus_volume() / SID_BUS_LOUDEST + 32768 + 128) >> 8;
		sid_bus_queue(due, 0x18, (uint8_t)(v > 255 ? 255 : v));
		return;
	}
	x += err;
	int v = (x + 32768 + 16) >> 5;
	v = v < 0 ? 0 : v > 2047 ? 2047 : v;
	err = x - (v * 32 - 32768);
	err = err > 16 ? 16 : err < -16 ? -16 : err;
	sid_bus_queue(due, (uint8_t)(SID_BUS_CMD | SFILE_SAMPLE | v >> 8), (uint8_t)v);
}

static void run(void)
{
	const uint32_t a = time_us_32();
	int16_t s[32];

	if (!goes(a)) return;
	if ((int32_t)(due - a) < 0) due = a;            /* behind, or silent for a while */
	if (!on && due - a < 1000) due = a + 1000;
	while ((int32_t)(due - time_us_32()) < LEAD_US) {
		on = mix(s, 32);
		if (!on) break;
		for (int i = 0; i < 32; i++) {
			send(s[i]);
			part += 1000000;
			due += part / rate;
			part %= rate;
		}
	}
	const uint32_t us = time_us_32() - a;
	if (us > work.most) work.most = us;
	work.sum += us;
}
static uint irq;
static bool tick(repeating_timer_t *t) { (void)t; irq_set_pending(irq); return true; }

void samples_init(void)
{
	sid_bus_init();
	sid_bus_set_volume(boot_volume(SID_BUS_LOUDEST));
	way = OLD_STARTS;
	if (sid_bus_wired()) {
		way = FINE_STARTS;
		sid_bus_snes(true);
		sid_bus_does(SID_BUS_SAMPLES);
	}
}

void samples_start(uint32_t hz, samples_mix m)
{
	static repeating_timer_t timer;

	rate = hz;
	mix = m;
	due = work.since = time_us_32();
	irq = (uint)user_irq_claim_unused(true);
	irq_set_exclusive_handler(irq, run);
	irq_set_priority(irq, PICO_LOWEST_IRQ_PRIORITY);
	irq_set_enabled(irq, true);
	add_repeating_timer_ms(-5, tick, NULL, &timer);
}

void samples_mute(bool m)
{
	muted = m;
	sid_bus_mute(m);
}

void samples_stats(void)
{
	struct sid_bus_stats s;
	struct sback b;
	const uint32_t now = time_us_32();
	const bool there = sid_bus_back(&b);

	sid_bus_get_stats(&s, true);
	printf("sound: %s, volume %d of %d; %.1f %% of the time, most %u us at once; late %u us, dropped %u, queued at most %u", way == FINE ? "11 bits" : way == OLD ? "8 bits" : "starts", sid_bus_volume(), SID_BUS_LOUDEST,
	       (double)(100.0f * (float)work.sum / (float)(now - work.since)), (unsigned)work.most, (unsigned)s.late_max, (unsigned)s.dropped, (unsigned)s.queued_max);
	if (there) printf("; the SIDKick's volume %d, its pauses %u", b.volume - 1, b.late);
	printf("\n");
	work.most = work.sum = 0;
	work.since = now;
}
