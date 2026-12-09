/*
 * @digi: sampled sound on the SID, a test clip from the flash (digi/clip.raw,
 * 16 kHz; tools/make_clip.py makes it). One write to $D418 per sample
 * (../common/sound/digi.c), the first step towards web radio. Heard on the
 * SID board, or on the Mac through the viewer.
 *
 * It takes the SID over as SID TUNES does: the clock's sounds wait, and
 * entering SID TUNES stops it.
 */
#pragma once

#include <stdbool.h>

/* "@digi [6581|8580] [16|22|32] [s0|s1|s2]": the table (the viewer's chip
 * setting), the rate in kHz, the noise shaping. Starts, or stops a clip that
 * plays. Defaults: 6581, 32 kHz, the second order (the first at 16 kHz). */
void digi_command(const char *args);
void digi_stop(void);
bool digi_playing(void);
/* Every frame: the samples due in the next 25 ms */
void digi_update(void);
