/*
 * The Vectrex's AY-3-8912 played on a SID: its register writes turned into SID register writes, as they come.
 * Not a sample stream: a few hundred writes a second, and nothing runs dry when the emulator is late.
 *
 * Similar, not the same: the AY's three channels on the SID's three voices.
 *  - a tone: a pulse wave, 50 %, at its pitch (above the SID's 3.9 kHz an octave down); noise: the SID's noise
 *    at the AY's noise rate.
 *  - both in a channel: there the tone switches the noise on and off. Up to 400 Hz (engines) the voice does the
 *    same: its wave changes between noise and a pulse that stays low. A faster tone goes to a voice whose channel is
 *    silent, or else isn't heard.
 *  - a channel's volume (4 bits, logarithmic): the envelope's sustain level (linear, the same loudness). Down
 *    it goes at once (decay 6 ms); up only with a new attack (2 ms to full, then 6 ms down to it).
 *  - the AY's envelope: one fall or rise as the SID's decay or attack at the nearest rate; a repeating one
 *    restarted every period, or, at the pitch of a note (a buzzer: no tone, no noise), the SID's sawtooth or
 *    triangle at that pitch.
 * Portable C, float only, no platform code.
 */
#ifndef AY2SID_H
#define AY2SID_H

#include <stdbool.h>
#include <stdint.h>

#define AY2SID_AY_HZ 1500000u   /* the Vectrex's AY clock, the same as its 6809's: times are its cycles */

/* A SID write: emit (ctx, at, reg, val); at: the AY's cycle, in the order of time */
typedef void (*ay2sid_emit) (void *ctx, uint32_t at, uint8_t reg, uint8_t val);

struct ay2sid_voice {
	uint8_t mode;              /* (ay2sid.c) */
	uint8_t level;             /* the sustain level sent, 0..15 */
	bool gate;
	uint32_t next, period;     /* a slow repeating envelope: the next restart, its period (cycles) */
	uint32_t turn, half;       /* noise switched by a tone: the next change, half the tone's period; 0: not */
	bool low;                  /* it is off */
	uint16_t tone;             /* noise with a tone too fast for that: its pitch (the SID's), for another voice */
	uint8_t helps;             /* this voice plays such a tone, for channel helps - 1 */
};

struct ay2sid {
	uint32_t sid_hz;
	ay2sid_emit emit;
	void *ctx;
	uint8_t ay[16];
	uint8_t sid[25];           /* as sent */
	struct ay2sid_voice v[3];
	uint32_t writes;           /* SID writes so far, for the statistics */
};

/* sid_hz: the SID's PHI2. Emits the SID's setup at cycle at: volume, pulse widths, no filter, all silent */
void ay2sid_init (struct ay2sid *t, uint32_t sid_hz, ay2sid_emit emit, void *ctx, uint32_t at);
/* The AY's register reg written with val at cycle at */
void ay2sid_write (struct ay2sid *t, int reg, int val, uint32_t at);
/* Up to cycle at: the restarts of slow repeating envelopes. Call it at the end of each stretch run */
void ay2sid_tick (struct ay2sid *t, uint32_t at);
/* All the SID's registers again at cycle at (after a flush of the SID: the state goes on) */
void ay2sid_resend (struct ay2sid *t, uint32_t at);

#endif
