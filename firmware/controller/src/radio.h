/*
 * Web radio on the SID: an MP3 stream over plain HTTP (Icecast/Shoutcast),
 * decoded by minimp3 (third_party/), mixed to mono, made loud and even, and
 * played as digis (digi_play.c). Needs Wi-Fi (@wifi).
 *
 *   @radio            the stations and what plays
 *   @radio 3          station 3 (with digi options after it: @radio 3 16 s1)
 *   @radio http://...  any MP3 stream
 *   @radio off        stop (so does @digi, or SID TUNES)
 */
#pragma once

void radio_command(const char *args);
/* Every frame: connects, retries, the status line every 10 s */
void radio_poll(void);
