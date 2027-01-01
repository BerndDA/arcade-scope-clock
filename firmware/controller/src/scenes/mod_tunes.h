/* MOD TUNES: the Amiga's .mod files (from the server, @server), mixed here (../../../common/mod/mod.c) and played as the web
 * radio is: samples to the SIDKick's DAC, or as digis on a real SID (digi_play.h). Left/right the song, A from its start.
 * With a USB stick on the SIDKick that plays the song itself, from there (stick_song): this only chooses, and draws what it tells.
 * Each plays to its end, fades out while it begins again, and the next one follows */
#pragma once

#include "mode.h"

extern const struct mode mod_tunes_mode;
bool mod_tunes_by_sidkick(void);         /* for keep_poll(): it shall stay as it is for that */
void mod_tunes_choose(int i);            /* the one to begin with */
