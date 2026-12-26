/*
 * Web radio on the SID: an MP3 stream over plain HTTP (Icecast/Shoutcast),
 * decoded by minimp3 (third_party/), mixed to mono, made loud and even, and
 * played as digis (digi_play.c). Needs Wi-Fi (@wifi).
 *
 *   @radio            the stations and what plays
 *   @radio 3          station 3 (with digi options after it: @radio 3 16 s1, @radio 3 sid)
 *   @radio http://...  any MP3 stream
 *   @radio off        stop (so does @digi, SID TUNES or a game)
 *
 * The WEB RADIO scene plays the station in the settings whenever it can
 * (Wi-Fi up): left/right change it, fire stops and plays.
 */
#pragma once

#include <stdbool.h>

#include "game.h"
#include "scope.h"

void radio_command(const char *args);
void radio_stations(const char *m3u);       /* the list from the server (roms.c): the chosen station stays, by its name */
const char *radio_station(void);            /* the chosen one's name, for the notes */
void radio_want(int n, const char *name);   /* from the notes: this one; "": the n-th */
void radio_enter(void);
void radio_leave(void);
/* The pad in the scene; true if the station changed (the settings: save them) */
bool radio_update(struct scope_input in);
void radio_draw(struct scope_dl *dl, float dt);
/* Every frame: connects, retries, the status line every 10 s */
void radio_poll(void);
