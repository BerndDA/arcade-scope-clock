/*
 * A file from the USB stick on the SIDKick (../../sidkick/src/stick) to the clock: what both say. To the SIDKick over the
 * SID's bus, back over the wire (sback.h's), up to SFILE_FASTEST. Both ends without hardware; ../../sidkick/test/stick.c.
 *
 * To get there: as to the SNES' sound chip (slink.h). Away: $FC, $F9 to $D41F, as from that.
 *
 * A request: a write to SFILE_BEGIN (the command), then the rest to SFILE_MORE, a byte each: a number (another each time),
 * the length of what follows (2), that, and the crc32 of all from the command on (4). Numbers have their low byte first.
 *   SFILE_FILE   from where on (4), how fast to answer, in 100,000 baud (1), the name, with its folders
 *   SFILE_WRITE  where in the file (4), how fast (1), how large the file is made if there is none (4), the name's length (1), the
 *                name, the bytes. Only in SFILE_OURS, and never behind the file's end: once it is there, nothing but its own
 *                sectors is written, no folder and no table. Answered by SFILE_IS
 *   SFILE_PART   as SFILE_WRITE, for a file of any size below SFILE_FOLDER (but not SFILE_OURS): its next bytes, to SFILE_NEW. From 0 on: a
 *                new one begins. The same ones again change nothing. SFILE_IS: how many there are, also if it is refused
 *   SFILE_WHOLE  the same: that was all. size: how many; data: its crc32 (4). Only if both are right it gets the name, instead of the one
 *                that has it
 *   SFILE_AWAY   the same: this file away, if it is there. data: any byte
 *   SFILE_SONG   how it is to sound (4): which one, any number, another for each new start; the volume (slink.h's, 0 to 14); SFILE_PAUSED,
 *                SFILE_DARK (the LED); 0; then as SFILE_FILE. A tracker's song (../mod) the SIDKick reads and plays itself, instead of the SNES. The
 *                same one again: only volume and pause. Answered every 20 ms, by SFILE_SONG, until something else is asked
 *   SFILE_DAC    the samples a second (2), how as above (SFILE_DARK), 0; how fast, unused. From then on each write to $08-$0F is a sample, the
 *                address' low three bits its upper ones: 11 bits, 1024 is silence. Played one after the other, 10 ms later; one that
 *                gets lost is only that. 0 samples a second: the SNES' sound again. Without an answer, but sback.h says so. To be
 *                repeated now and then: the same again changes nothing
 * From then on nothing else comes over the wire (but after SFILE_DAC). The answer, packets:
 *   SFILE_HEAD, what it is, the request's number, length (2), data, crc32 from "what it is" on
 *   SFILE_IS     a sfile_result, the file's length (4)
 *   SFILE_SONG   ../mod/told.h
 *   SFILE_DATA   where in the file (4), then up to SFILE_MOST bytes; one after the other to the file's end
 * Nobody says that it got one. If one is missing the clock asks anew, from there on: what was on its way has the old number.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sload.h"                      /* sload_crc */

enum { SFILE_BEGIN = 0x10, SFILE_MORE = 0x00, SFILE_HEAD = 0xC3, SFILE_FILE = 'F', SFILE_WRITE = 'W', SFILE_IS = 'I', SFILE_DATA = 'D', SFILE_SONG = 'M', SFILE_DAC = 'S',
       SFILE_PART = 'P', SFILE_WHOLE = 'E', SFILE_AWAY = 'X' };
#define SFILE_FASTEST 94                /* 9.375 Mbaud: both UARTs run with 150 MHz. What the clock asks for: stick.c there */
#define SFILE_SAMPLE 0x08               /* where the samples go */
enum { SFILE_PAUSED = 1, SFILE_DARK = 2 };
enum { SFILE_MOST = 1024, SFILE_NAME = 96, SFILE_ROUND = 9, SFILE_BYTES = 2560, SFILE_LARGEST = 65536 };     /* ROUND: a packet is that much longer than its data; BYTES: written at once; LARGEST: a file that is made */
#define SFILE_FOLDER "scope-clock/"
#define SFILE_OURS SFILE_FOLDER "state/"
#define SFILE_NEW SFILE_FOLDER "new.tmp"
#define SFILE_REQUEST (4 + 10 + SFILE_NAME + SFILE_BYTES + 4)
enum sfile_result {
	SFILE_OK,
	SFILE_WAIT,                     /* no stick yet: ask again */
	SFILE_NO_DISK, SFILE_NO_FAT, SFILE_NO_FILE,
	SFILE_BROKEN,                   /* stopped while reading */
	SFILE_NOT_WRITTEN,
	SFILE_STARTS                    /* as SFILE_WAIT, but there is one: it is worth waiting */
};

static inline uint32_t sfile_get(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static inline void sfile_put(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> 8 * i); }

/* The SIDKick's end: the bus' writes. data, n, size: of a SFILE_WRITE; data lies in the request. fill: 0, or write is one of SFILE_PART, _WHOLE, _AWAY */
struct sfile_ask { uint8_t number, speed, fill; bool write, song, dac; uint32_t from; char name[SFILE_NAME + 1]; const uint8_t *data; uint32_t n, size; };
struct sfile_heard { uint32_t n; uint8_t b[SFILE_REQUEST]; };
bool sfile_heard(struct sfile_heard *h, uint8_t adr, uint8_t val, struct sfile_ask *a);         /* true: a request is whole */
/* A packet, its data already at out + 5 (SFILE_DATA: the place before it). Returns its length */
static inline uint32_t sfile_sounds(uint8_t which, uint8_t volume, uint8_t how) { return which | (uint32_t)volume << 8 | (uint32_t)how << 16; }
uint32_t sfile_pack(uint8_t *out, uint8_t what, uint8_t number, uint32_t len);

/* The clock's end */
uint32_t sfile_request(uint8_t *out, const struct sfile_ask *a);        /* the first byte to SFILE_BEGIN, SFILE_REQUEST bytes at most. 0: the name or the data are too long */
struct sfile_rx {
	const uint8_t *ring;
	uint32_t mask, rd;              /* its size - 1; read so far, counting on */
	struct sfile_ask ask;
	uint32_t got, size, crc;        /* crc32 of all there is so far */
	bool known;                     /* the size is */
	uint8_t result;
	uint32_t bad, gaps;             /* packets that weren't whole; missing ones */
	void (*song)(const uint8_t *d, uint32_t n);     /* gets each SFILE_SONG of this request; NULL: they are skipped */
	uint8_t b[SFILE_MOST + 4 + SFILE_ROUND];
};
/* Looks at what came, up to wr (counting on). Data go to take. Returns true if the clock has to ask anew, from got on */
bool sfile_take(struct sfile_rx *r, uint32_t wr, void (*take)(uint32_t at, const uint8_t *d, uint32_t n));
