/*
 * Where the clock's files come from: for SNES TUNES and the games (roms.h) the USB stick on the SIDKick (stick.h), which is the
 * SNES' sound chip meanwhile and can read it; its folder scope-clock has what the server serves. Without one, and for the others: the gamepad's SD card (../../../odroid-go-gamepad/src/files.cpp) if a pad is
 * connected that has one, else the server (make serve, @server). Both serve the same: lists, and files by their crc32,
 * so it doesn't matter which of them a file comes from. fetch.c asks here for every "http://files/..." and takes the
 * server if the pad hasn't got it; "http://pad/..." is the pad alone (times.c).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FILES_URL "http://files/"
#define FILES_PAD_URL "http://pad/"
#define FILES_STICK_URL "http://stick/"      /* the stick, if it may be asked now, else as FILES_URL */
#define FILES_STICK_FOLDER "scope-clock"

enum files_find { FILES_NOWHERE, FILES_WAIT, FILES_AT };

bool files_stick(void);              /* the stick may be asked: the SIDKick can, and it didn't fail within the last minute */
void files_stick_failed(const char *why);  /* not from it, for a minute */
void files_stick_again(void);        /* but now */
bool files_ready(void);              /* something can be asked now: the stick, or the Wi-Fi is there and a server or a pad */
bool files_any(void);                /* there is a server, a pad with files, or the stick: worth a try */
bool files_or_stick(void);           /* the same, or a stick for which the SIDKick has to change first (keep.h): SNES TUNES, MOD TUNES, COMICS */
bool files_pad(void);                /* the pad may be asked now: connected, and it didn't fail within the last minute */
bool files_pad_new(void);            /* once for each pad that connects */
/* Its address, "192.168.178.50:8766". WAIT: it was asked and joins the Wi-Fi; again soon. NOWHERE: not from it */
enum files_find files_pad_find(char *host, size_t n);
void files_pad_used(void);           /* it answered: no need to ask it again soon */
void files_pad_failed(const char *why);   /* not from it, for a minute */
const char *files_pad_why(void);     /* why files_pad() says no, or the last try failed: "no SD card", "not connected", ... */
uint32_t files_pad_ip(void);         /* while it surely serves, for the boot loader; else 0 */
const char *files_name(void);        /* for a text: "the gamepad", or the server's address: the one used last, or next */
enum files_from { FROM_SERVER, FROM_PAD, FROM_STICK };
void files_came_from(enum files_from f);
enum files_from files_from(void);    /* the last one */
