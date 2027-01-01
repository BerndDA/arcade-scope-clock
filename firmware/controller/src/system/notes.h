/*
 * What changes often and may be lost: the scene, the radio's station and what a scene's own menu sets (SNES TUNES' order, SID TUNES' choice, the clock's 12 hours, chimes and crazy sounds, the SIDKick's LED in three scenes), and the volume. Not in the flash (settings.h) but on the
 * USB stick (only from the clock's face, where nobody misses the SID for 3 s: keep.h), the pad's card and the server (@server; tools/serve.py: PUT and GET /state/clock), as text, numbered by the time: the newer
 * ones count, should one of them have been away. After the start they are asked for once the
 * Wi-Fi is there, also if something was chosen meanwhile: that stays, the rest comes from them; until then, without a server, or if nobody knows them: the digital clock.
 */
#pragma once

#include <stdbool.h>

#include "menu.h"

void notes_start(void);              /* the clock runs: from here on a change counts */
void notes_scene(enum scene s);      /* it is on now: to be found again */
void notes_station(void);            /* settings.station has changed */
enum note_option { NOTE_SNES = 1, NOTE_TUNES = 2, NOTE_HOURS = 4, NOTE_CHIMES = 8, NOTE_CRAZY = 16, NOTE_RADIO_LED = 32, NOTE_MOD_LED = 64, NOTE_GAMEBOY_LED = 128, NOTE_VOLUME = 256 };
void notes_option(enum note_option o);      /* and so has a value of a scene's own menu, or the volume */
/* From the main loop. One small fetch at a time, only while the scene needs none */
void notes_poll(void);
bool notes_want_stick(void);         /* there is something to do on the stick */
