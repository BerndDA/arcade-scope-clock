/*
 * Where the clock's files come from: the USB stick on the SIDKick (stick.h), which can read it while it is the SNES' sound
 * chip; its folder scope-clock has what the server serves. Without one, and for what it hasn't got: the server (make serve,
 * @server). Both have the same: lists, and files by their crc32, so it doesn't matter which of them a file comes from.
 * fetch.c asks here for every "http://stick/..." and "http://files/...".
 */
#pragma once

#include <stdbool.h>

#define FILES_URL "http://files/"            /* the server */
#define FILES_STICK_URL "http://stick/"      /* the stick, if it may be asked now, else as FILES_URL */
#define FILES_STICK_FOLDER "scope-clock"

bool files_stick(void);              /* the stick may be asked: the SIDKick can, and it didn't fail within the last minute */
void files_stick_failed(const char *why);  /* not from it, for a minute */
void files_stick_again(void);        /* but now */
bool files_ready(void);              /* something can be asked now: the stick, or the Wi-Fi is there and a server */
bool files_any(void);                /* there is a server, or the stick: worth a try */
bool files_or_stick(void);           /* the same, or a stick for which the SIDKick has to change first (keep.h): SNES TUNES, MOD TUNES, COMICS */
const char *files_name(void);        /* for a text: "the USB stick", or the server's address: the one used last, or next */
enum files_from { FROM_SERVER, FROM_STICK };
void files_came_from(enum files_from f);
enum files_from files_from(void);    /* the last one */
