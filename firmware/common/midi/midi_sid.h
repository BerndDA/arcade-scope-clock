/*
 * MIDI files on one SID: up to 16 channels arranged for its three voices as
 * they come (firmware/sid-bridge over Bluetooth, midi_wav on the host).
 *
 * - Voice 1, the melody: the channel that looks most like one (high, loud,
 *   one note at a time), kept while it goes on playing.
 * - Voice 2, the harmony: what is left, up to four notes as a fast arpeggio.
 * - Voice 3, the bass, and over it the drums of channel 10: short sounds that
 *   interrupt it, as C64 tunes do.
 * With few notes each has a voice of its own, without arpeggio.
 *
 * Every MS_TICK_US the registers are brought up to date. What is heard is
 * MS_DELAY ticks behind what came in: a voice about to start a note is
 * silenced before it ("hard restart"), or its envelope might start late (the
 * SID's ADSR bug). A file doesn't mind the delay.
 *
 * Plain C, float only.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define MS_TICK_US 5000
#define MS_DELAY   8      /* ticks: 40 ms, longer than the ADSR bug's 33 ms */

/* write: one register, now. clock_hz: the SID's PHI2 */
void ms_init(void (*write)(uint8_t reg, uint8_t val), uint32_t clock_hz);
/* The SID was somebody else's meanwhile: every register again. Instruments, volumes and notes stay */
void ms_resume(void);
/* A channel message (status 0x80-0xEF) */
void ms_midi(uint8_t status, uint8_t d1, uint8_t d2);
/* Every MS_TICK_US */
void ms_tick(void);
/* All notes off and the channels as at the start (a new file, the connection lost) */
void ms_stop(void);
/* Nothing is heard or will be */
bool ms_idle(void);

/* For tests: what voice v (0-2) plays now: the note (an arpeggio's current one), -1 none, -2 a drum */
int ms_voice_note(int v);
