/*
 * One kind of files from the server in the settings (@server; tools/serve.py): its index, then the files one by one
 * into the modes' shared RAM (MODE_REMOTE). While one is used the next is fetched, too, so it is there when it is
 * chosen: one lies at the buffer's start, the other at its end, if they fit. For SID TUNES, COMICS, SNES TUNES and MOD TUNES. A lost server:
 * everything from the index on again, every few seconds.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define REMOTE_MAX  1024      /* files of a kind */
#define REMOTE_LISTS 676      /* further lists of a kind */
#define REMOTE_ROOM 0x12000   /* the largest .sid file is 64 KB and its header; a .spc has 66 KB */

enum remote_state {
	REMOTE_OFF,
	REMOTE_WIFI,      /* waits for the Wi-Fi */
	REMOTE_INDEX, REMOTE_FILE,   /* on their way: the list, the chosen file */
	REMOTE_READY,     /* the chosen file is here */
	REMOTE_FAILED,    /* remote_error(); it tries again by itself */
};

/* The scene starts; the shared RAM's MODE_REMOTE is fresh. to: the scene's own memory for the files, of this size;
 * NULL: ROOM bytes in MODE_REMOTE_BUF, which must be fresh, too. kind: "tunes". shuffled: in a random order, a new one each
 * time, that begins with the list's file place (-1: any); else as in the list, from place on. A kind with more files than one list holds has further ones (tools/hvsc.py),
 * and the first says how many: "SCOPE1 <files> <lists>"; they are tunesaa, tunesab, ... Shuffled, one of them all is taken
 * at random, and after its last file another; else only the first counts */
void remote_start(const char *kind, bool shuffled, int place, uint8_t *to, uint32_t size);
void remote_stop(void);       /* before the scene leaves the shared RAM */
/* Every frame. True: the chosen file has just come */
bool remote_poll(void);
/* The next one (1) or the one before (-1). True: it is here already; else the old one is gone, too, and remote_poll()
 * says when it is here. 0: the same one again, as it is there. Nothing without a list */
bool remote_step(int by);
/* Right after remote_start: first from the USB stick, in sessions of keep.h: the scene is silent while it waits for a file.
 * In one session it gets the files that come next, too, as many as fit. The stick's memory lies behind them, also in the `behind` bytes that
 * follow `to` and are the scene's: they are lost whenever it waits. Without a stick, or if that hasn't got them: as without this call */
void remote_sessions(uint32_t behind);
/* After that: only the list, no file: READY without one (remote_file: NULL). Without a stick as without this call */
void remote_names(void);
bool remote_by_stick(void);            /* the list and the files are from there */
bool remote_wants_stick(void);         /* for keep_poll(): it waits for a file from there */
/* Right after remote_start: false: only the kind's first list, not the further ones */
void remote_further(bool on);
/* The other order from now on; the chosen file stays */
void remote_shuffle(bool on);
/* So many steps to the next group's first file (the names' part before a /: a game's songs) */
int remote_next_group(void);

enum remote_state remote_state(void);
bool remote_listed(void);     /* there is a list to step through */
int remote_place(void);      /* in the order it plays, */
int remote_number(void);     /* and in the list */
int remote_count(void);       /* 0 until the list is here */
uint32_t remote_crc(void);    /* the chosen file's: its name there */
const uint8_t *remote_file(uint32_t *size);   /* the chosen one, when READY; it stays until the next step */
const char *remote_error(void);
void remote_hint(char *s, size_t n);   /* for the picture, while there is no file */

/* Also for roms.c. An index (tools/serve.py): "SCOPE1 <files>[ <further lists>]", then "<bytes> <crc32> <name>" a line */
struct remote_line { uint32_t size, crc; const char *name; int len; };   /* the name isn't ended */
bool remote_index(const char **p);                          /* it is one; p goes behind its first line */
bool remote_next(const char **p, struct remote_line *l);    /* false: the end, or not such a line */
void remote_waits(char *s, size_t n);                       /* what there is to wait for: the server's name, the Wi-Fi, the file */
