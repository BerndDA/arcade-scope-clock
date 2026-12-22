/*
 * The Game Boy's sound chip played on a SID: its register writes turned into SID register writes, as they come (as
 * ../vectrex/ay2sid.h does for the AY). Four channels on three voices:
 *  - the two pulses and the wave channel have a voice each. A pulse keeps its pitch, its duty and its volume (the
 *    sustain level follows it step by step); the wave becomes the SID waveform that is nearest to its harmonics.
 *  - the noise has none: a drum borrows a voice, a silent one if there is one, or the quieter pulse, and gives it
 *    back when it is over, or for the next note once it has been heard.
 * Portable C, float only, no platform code.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define GB2SID_HZ 4194304u               /* times are the Game Boy's cycles; they may wrap */

/* A SID write; at: the cycle, never before the last one's */
typedef void (*gb2sid_emit)(void *ctx, uint32_t at, uint8_t reg, uint8_t val);

struct gb2sid {
	float fn_hz;                     /* the SID's frequency register for 1 Hz */
	float noise_max;                 /* its fastest noise, steps a second */
	gb2sid_emit emit;
	void *ctx;
	uint8_t gb[0x30];                /* $FF10 on, as written */
	uint8_t sid[25];                 /* as sent */
	struct gb2sid_channel {
		bool on, dac, timed, up;
		uint8_t vol, pace, wait;     /* the envelope */
		uint16_t len;
		uint32_t since;              /* its last start */
	} ch[4];
	struct { bool on; uint8_t wait; uint16_t freq; } sweep;
	struct { bool gate, rising; uint8_t level; } v[3];
	int8_t drum;                     /* the voice the noise has, -1: none */
	bool drum_over;                  /* it had to give it back */
	uint8_t step;                    /* the 512 Hz sequencer's */
	uint32_t next;
	bool wave_new;
	uint8_t wave;                    /* the wave channel's SID waveform ... */
	uint16_t wave_pw;
	uint8_t wave_mul;                /* ... at 1 or 2 times its pitch ... */
	float wave_gain;                 /* ... and its loudness to it */
	uint32_t writes, drums, borrowed;   /* for the statistics */
};

/* sid_hz: the SID's PHI2. Emits its setup at cycle at */
void gb2sid_init(struct gb2sid *t, uint32_t sid_hz, gb2sid_emit emit, void *ctx, uint32_t at);
/* $FF10 + reg (0 to $2F) */
void gb2sid_write(struct gb2sid *t, int reg, uint8_t val, uint32_t at);
uint8_t gb2sid_read(struct gb2sid *t, int reg, uint32_t at);
/* Up to cycle at: envelopes, sweep, notes that end. At the end of each stretch run */
void gb2sid_tick(struct gb2sid *t, uint32_t at);
/* All the SID's registers again (after a flush of the SID: the state goes on) */
void gb2sid_resend(struct gb2sid *t, uint32_t at);
