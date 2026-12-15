/* BLE-MIDI packets, see midi_ble.h */
#include "midi_ble.h"

#include <stdbool.h>

#define JUMP_US 250000    /* a message due so far from now: the sender's clock has jumped */
#define CREEP_US 20       /* a packet: follows a clock that runs slower than ours */

static bool synced, sysex;
static uint8_t running;
static uint32_t offset;   /* our us at the sender's 0, for the fastest packets */
static uint16_t last_ts;  /* 13 bits */
static uint32_t ts_ms;    /* unwrapped */
static uint32_t last_due;
uint32_t mb_late, mb_late_max;

void mb_reset(void)
{
	synced = sysex = false;
	running = 0;
}

static void sync(uint32_t now)
{
	offset = now - ts_ms * 1000;
}

static uint32_t due_of(uint16_t ts, uint32_t now)
{
	uint16_t d = (uint16_t)((ts - last_ts) & 0x1FFF);

	if (!synced) {
		ts_ms = ts;
		last_ts = ts;
		last_due = now;
		synced = true;
		sync(now);
	} else if (d < 0x1000) {     /* forwards */
		ts_ms += d;
		last_ts = ts;
	} else {                     /* a little back: take it as the same time; far: caught below */
		ts_ms -= 0x2000u - d;
		last_ts = ts;
	}
	int32_t late = (int32_t)(now - (offset + ts_ms * 1000));   /* against the fastest packet */
	if (late < -JUMP_US || late > JUMP_US) sync(now);          /* after a long silence 13 bits don't tell the time */
	else if (late < 0) sync(now);                              /* faster still */
	uint32_t due = offset + ts_ms * 1000 + MB_JITTER_US;
	if ((int32_t)(due - now) < 0) {
		mb_late++;
		if (now - due > mb_late_max) mb_late_max = now - due;
		due = now;
	}
	if ((int32_t)(due - last_due) < 0) due = last_due;
	last_due = due;
	return due;
}

static int data_bytes(uint8_t st)
{
	if (st < 0xF0) return (st & 0xE0) == 0xC0 ? 1 : 2;
	return st == 0xF2 ? 2 : st == 0xF1 || st == 0xF3 ? 1 : 0;
}

void mb_packet(const uint8_t *p, int len, uint32_t now,
	       void (*out)(uint32_t, uint8_t, uint8_t, uint8_t))
{
	if (len < 2 || (p[0] & 0xC0) != 0x80) return;
	uint16_t hi = (uint16_t)((p[0] & 0x3F) << 7), lo = 0;
	uint32_t due = now;
	bool have_lo = false;
	int i = 1;

	offset += CREEP_US;
	running = 0;                         /* it doesn't reach across packets */
	while (i < len) {
		if (p[i] & 0x80) {           /* a time stamp, perhaps a status after it */
			uint16_t t = p[i++] & 0x7F;
			if (have_lo && t < lo) hi = (uint16_t)((hi + 0x80) & 0x1FFF);
			lo = t;
			have_lo = true;
			due = due_of(hi | lo, now);
			if (i < len && p[i] & 0x80) {
				uint8_t st = p[i++];
				if (st >= 0xF8) continue;        /* clock and such, may come inside anything */
				if (st == 0xF7) { sysex = false; continue; }
				sysex = st == 0xF0;
				running = st;
				if (sysex) continue;
				if (st > 0xF0 && !data_bytes(st)) { running = 0; continue; }
			}
		}
		if (sysex) {                 /* its data, up to the next time stamp */
			while (i < len && !(p[i] & 0x80)) i++;
			continue;
		}
		if (!running) {              /* out of step: to the next time stamp */
			while (i < len && !(p[i] & 0x80)) i++;
			continue;
		}
		int n = data_bytes(running);
		if (i + n > len || p[i] & 0x80 || (n == 2 && p[i + 1] & 0x80)) {
			if (i < len && !(p[i] & 0x80)) i++;
			else if (i + n > len) return;
			continue;
		}
		if (running < 0xF0) out(due, running, p[i], n == 2 ? p[i + 1] : 0);
		else running = 0;
		i += n;
	}
}
