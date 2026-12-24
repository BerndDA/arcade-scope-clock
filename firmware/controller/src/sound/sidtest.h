/*
 * "@sidtest": a fixed test on the SID, to find a missing or stuck bus line
 * (a loose jumper on a breadboard): each step uses known lines and is named
 * on the serial console as it plays.
 *
 *  1. Voices: 440 Hz, voice 1, 2, 3 in turn (the address lines).
 *  2. Data bits: voice 1, sawtooth, the frequency's high byte with one bit
 *     set, D0 to D7: an octave ladder from 15 Hz to 1.9 kHz. A missing bit
 *     is a silent step, a stuck one changes every step.
 *  3. Volume: a 440 Hz triangle, $D418 counted down 15 to 0 (D0-D3).
 *
 * It takes the SID like @digi: the clock's sounds wait. Not in SID TUNES or
 * WEB RADIO, which have the SID.
 */
#pragma once

#include <stdbool.h>

void sidtest_command(void);   /* start; while it runs: stop */
void sidtest_stop(void);
bool sidtest_running(void);
void sidtest_update(void);    /* every frame */

/* "@sidline": listens for a second on the wire back from the SIDKick (GP1) while its tryout firmware (firmware/sidkick,
 * key a) sends bytes that count up; baud 0: 1,000,000. The picture stands still meanwhile */
void sidline_command(unsigned baud);
