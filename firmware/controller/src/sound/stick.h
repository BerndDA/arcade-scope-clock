/*
 * Files from the USB stick on the SIDKick (../../../sidkick, "A USB stick"; the protocol: ../../../common/snes/sfile.h).
 * Its firmware for the SNES' sound reads it, so only while the SIDKick is that (sid_bus_snes, sid_bus_up), and no song
 * plays: the requests go over the same bus. fetch.c asks here for SNES TUNES, keep.c for what the clock
 * and the games keep.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum stick_state { STICK_IDLE, STICK_BUSY, STICK_DONE, STICK_FAILED };

/* name: with its folders. At most max bytes to `to`. Its memory is in SNES TUNES' part of the shared RAM, or where stick_memory() says. What comes over the wire the DMA takes, 55 ms of it at most */
void stick_get(const char *name, uint8_t *to, uint32_t max);
/* n bytes (SFILE_BYTES at most) into a file below SFILE_OURS, from `at` on: in place; if there is none yet it is made, size bytes
 * long. data stays until it is over. Written twice if its answer got lost */
void stick_put(const char *name, uint32_t at, const uint8_t *data, uint32_t n, uint32_t size);
/* As the clock fills it (fill.h): SFILE_PART, _WHOLE or _AWAY, see sfile.h. data stays until it is over */
void stick_fill(uint8_t what, const char *name, uint32_t at, const uint8_t *data, uint32_t n, uint32_t size);
/* A tracker's song that the SIDKick reads and plays itself (SFILE_SONG), and what it tells about it. Every frame, with the
 * same `which` as long as it shall not start anew; volume: sid_bus_volume(); how: SFILE_PAUSED, SFILE_DARK. news: *t is new, it may be that often. FAILED
 * (stick_error): it hears nothing, or not any more. Its memory first (stick_memory). Over by stick_stop */
struct told;
enum stick_state stick_song(const char *name, uint8_t which, uint8_t volume, uint8_t how, struct told *t, bool *news);
#define STICK_MEM (2u * 16384 + 2048)
#define STICK_LEAST 5632u               /* works anywhere: 2 KB of it the ring */
/* Other memory for the next files: a ring as large as fits into these n bytes, a small one with a slower wire; from STICK_MEM on it is the
 * whole speed. false: too small. NULL: its own again. Not while a file comes, and then nothing that is kept (stick_spare) */
bool stick_memory(uint8_t *at, uint32_t n);
/* Its whole own memory elsewhere: STICK_MEM bytes, also for writing */
void stick_memory_whole(uint8_t *at);
#define STICK_SPARE 5120u
uint8_t *stick_spare(void);             /* so much of its memory for who asks, until the modes' RAM is another's */
enum stick_state stick_poll(void);      /* every frame */
void stick_stop(void);                  /* also in the middle; nothing if it is over */
uint32_t stick_got(void);
uint32_t stick_size(void);              /* 0: not known yet */
const char *stick_error(void);
bool stick_has_not(void);               /* after FAILED: the stick is there, the file isn't */
bool stick_none(void);                  /* after FAILED: there is no stick that can be read */

/* @stick [BAUD] NAME: a file, its crc32 and how long it took; it isn't kept. In the test pattern, where the modes' RAM is
 * free. The SIDKick is the SNES' sound chip for it, and for 4 s after: the next file begins at once.
 * ram: for a ring of 32 KB, aligned to that, and STICK_MEM's rest; if it doesn't fit, its own */
bool stick_command(const char *args, uint8_t *ram, uint32_t n);   /* false: it says why */
void stick_command_poll(void);          /* every frame */
bool stick_command_busy(void);
void stick_command_leave(void);         /* the SID again; also in the middle */
