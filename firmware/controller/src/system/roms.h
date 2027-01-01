/*
 * The games from the USB stick on the SIDKick, or from the server in the settings (@server; tools/serve.py): the C64's (a state of the machine each), the
 * Vectrex's and the Game Boy's cartridges. Their list, /games.txt, is kept, so the menu has the names; the file of
 * the one that is played is fetched into the modes' shared RAM when its scene starts, and stays there while it plays.
 * With the list or the file missing it tries again by itself, every few seconds.
 * The stick comes first: its list holds as long as the clock runs, and the files come from it, in a session of keep.h: 4 s
 * without the SID. The stick's memory lies in the shared RAM meanwhile, beside the file's place. The server is asked without a
 * stick, or if that has no list, or wasn't there for it within STICK_US (somebody plays).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ROMS_MAX 64            /* games in the list */
#define ROMS_NAME 24           /* with the 0 */

enum rom_kind { ROM_C64, ROM_VECTREX, ROM_GAMEBOY, ROM_FIRMWARE, ROM_KINDS };   /* "c64/", "vectrex/", "gameboy/", "firmware/" */

/* The main loop, every frame but while VICE or a video has the clock: fetches the list when there is none yet */
void roms_poll(void);
void roms_look_again(void);    /* the list may have changed (the menu opens): fetched anew, the old one stays until then */
void roms_forget(void);        /* another server */

bool roms_known(void);         /* the list is here */
bool roms_reached(void);       /* and the server answered when it was last asked, or it is the stick's */
bool roms_from_stick(void);    /* the list is the stick's, and that is still there */
bool roms_may_come(void);      /* no list yet, but there is somebody to ask */
/* For keep_poll(): there is something to get from the stick; and the scene waits for its file, the SID isn't used */
bool roms_wants_stick(void);
bool roms_waits(void);
/* The scene has all its files: the SID again, before its first sound (nothing if no stick was used) */
void roms_all_here(void);
int roms_count(enum rom_kind k);
const char *roms_name(enum rom_kind k, int i);          /* "" if there is none */
bool roms_there(enum rom_kind k, const char *name);
bool roms_radio_asked(void);   /* the radio's stations (radio.txt, fetched after the list): here, or there are none, or no answer */
/* The one chosen in the menu; not stored */
int roms_chosen(enum rom_kind k);
void roms_choose(enum rom_kind k, int i);
void roms_step(enum rom_kind k, int dir);
const char *roms_label(enum rom_kind k);                /* its name, or why there is none */

/* A program for the boot loader (firmware/boot) is there, by name: DOOM, CLOCK, ... Only the list's word */
bool roms_firmware(const char *name);
bool roms_program(const char *name, uint32_t *size, uint32_t *crc);   /* the same, and which file it is */
const char *roms_title(const char *name);               /* what people call it; "": the list doesn't say */

/* A game's file to `to`, at most max bytes; at_end: to the end of these. By its name, or NULL: the list's i-th.
 * The memory is ours until roms_stop() */
void roms_load(enum rom_kind k, const char *name, int i, uint8_t *to, uint32_t max, bool at_end);
bool roms_loaded(void);        /* every frame. True once: it is here, whole */
const uint8_t *roms_file(uint32_t *size);
void roms_stop(void);          /* before the scene leaves the shared RAM */
void roms_hint(char *s, size_t n);   /* for the picture meanwhile */
