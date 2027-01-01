/*
 * What changes, on the USB stick of the SIDKick: the games' saves and the clock's notes (times.c, notes.c ask by fetch.c's
 * "http://keep/state/NAME"), in the stick's files scope-clock/state/NAME. A power cut may come at any moment, also while
 * the stick writes. So each file has two slots that are written in turn, and its size never changes: what is hit is the
 * slot with the older contents, or the new one isn't whole, and the other counts.
 *   A slot, 2560 bytes: "KEPT", a number that counts on (4), the length (4), crc32 of these 12 and the contents (4), them.
 *
 * The SIDKick reads the stick only as the SNES' sound chip, without the SID meanwhile, about 3 s. So it is done where
 * nobody hears it: a session, on the clock's face without any sound, for all there is to do at once.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "stick.h"

#define KEEP_URL "http://keep/"

/* From the main loop, before those who ask. quiet: now it may be (the modes' RAM is free, too); wants: there is something to
 * do. quiet no longer: the session ends, in the middle or not. files: it is for a game's file (roms.c), in a scene that waits
 * for it: nothing that is kept meanwhile, the RAM isn't free */
void keep_poll(bool quiet, bool wants, bool files);
void keep_goes_on(void);        /* every frame: it may last, it is no file (MOD TUNES: the SIDKick plays its song itself) */
void keep_leave(void);          /* the SID again, at once. Nothing without a session */
bool keep_open(void);           /* a file may be asked for: one that is kept, */
bool keep_ready(void);          /* or another, by FILES_STICK_URL (files.h) */
bool keep_expected(void);       /* there may be a stick: not without the SIDKick and its wire, nor after none was found */
void keep_again(void);          /* then look once more */
void keep_none(void);           /* another found out that there is none */

/* For fetch.c, with keep_open(). One at a time; path: "/state/NAME" */
void keep_get(const char *path, uint8_t *to, uint32_t max);
void keep_put(const char *path, const uint8_t *data, uint32_t n);       /* data stays until it is over */
enum stick_state keep_look(void);       /* every frame */
void keep_stop(void);
uint32_t keep_size(void);
const char *keep_error(void);           /* "... (404)": the stick has none */
