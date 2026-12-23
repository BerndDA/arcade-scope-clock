/*
 * What changes often and may be lost: the scene and the radio's station. Not in the flash (settings.h) but on the
 * server (@server; tools/serve.py: PUT and GET /state/clock), as text. After the start they are asked for once the
 * Wi-Fi is there; until then, without a server, or if nobody knows them: the digital clock.
 */
#pragma once

#include <stdbool.h>

#include "menu.h"

void notes_start(void);              /* the clock runs: from here on a change counts */
void notes_scene(enum scene s);      /* it is on now: to be found again */
void notes_station(void);            /* settings.station has changed */
/* From the main loop. One small fetch at a time, only while the scene needs none */
void notes_poll(void);
