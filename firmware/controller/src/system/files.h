/*
 * Where the clock's files come from: the gamepad's SD card (../../../odroid-go-gamepad/src/files.cpp) if a pad is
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

enum files_find { FILES_NOWHERE, FILES_WAIT, FILES_AT };

bool files_any(void);                /* there is a server, or a pad with files: worth a try */
bool files_pad(void);                /* the pad may be asked now: connected, and it didn't fail within the last minute */
bool files_pad_new(void);            /* once for each pad that connects */
/* Its address, "192.168.178.50:8766". WAIT: it was asked and joins the Wi-Fi; again soon. NOWHERE: not from it */
enum files_find files_pad_find(char *host, size_t n);
void files_pad_used(void);           /* it answered: no need to ask it again soon */
void files_pad_failed(const char *why);   /* not from it, for a minute */
const char *files_pad_why(void);     /* why files_pad() says no, or the last try failed: "no SD card", "not connected", ... */
uint32_t files_pad_ip(void);         /* while it surely serves, for the boot loader; else 0 */
const char *files_name(void);        /* for a text: "the gamepad", or the server's address: the one used last, or next */
void files_came_from(bool pad);
