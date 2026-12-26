/*
 * The clock's own sounds (../common/sound/sid_driver.c): the games' effects,
 * BEAM RUNNER's theme while a game runs, the Westminster chimes every
 * quarter hour. Their writes go to the SID board's bus and to the Mac viewer,
 * as SID TUNES' do. Not while SID TUNES plays: that has the SID.
 */
#pragma once

#include <stdbool.h>

#include "scope.h"

void sound_init(void);   /* after sid_bus_init() */

/* SID TUNES takes the SID over (sounds stop), or gives it back (reset by
 * the tunes: the volume again) */
void sound_pause(void);
void sound_resume(void);

/* Cut the sounds off (the trailer's, when its scene is left) */
void sound_stop(void);

/* While sound_pause()d: a note (MIDI's number) on one of the three voices, held until the next; 0: it fades.
 * The chip holds it by itself, also while the flash is written */
void sound_note(int voice, int note);

/* Once a frame (50 Hz), after the game's update: its effects, the theme in
 * BEAM RUNNER, the chimes (not over the trailer), then the driver's tick */
void sound_frame(bool runner, bool trailer, const struct scope_time *t);
