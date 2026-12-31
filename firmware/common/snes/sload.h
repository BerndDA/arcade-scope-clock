/*
 * New firmware for the SIDKick over the SID's bus (../../sidkick, #27): where what lies in its flash, and what the clock
 * and the updater there say to each other. To the SIDKick over the bus, back over the wire (sback.h's, 1 Mbaud).
 *
 * To get there: as to the SNES' sound chip (slink.h), only the word is UPDT. The updater then waits for packets, and
 * starts the chip anew after SLOAD_IDLE_US without one, if there is a SID to start. $FC, $F9 to $D41F: at once.
 *
 * A packet to it: a write to SLOAD_BEGIN (the command), then the rest to SLOAD_MORE, a byte each: a number (any; it
 * comes back in the answer), the length of what follows (2), that, and the crc32 of all from the command on (4). Numbers have
 * their low byte first. What isn't whole isn't answered: the clock says it again, which does no harm with any of them.
 * It hears nothing while it works on one: the next only after the answer, or after SLOAD_WAIT_US without.
 * An answer: SLOAD_HEAD, the command, its number, length (2), a sload_result, what there is to tell, crc32 from the command on.
 *
 *   SLOAD_INFO                          -> struct sload_info, as it lies
 *   SLOAD_SUMS   sector, how many (2 each)  -> their crc32s, up to SLOAD_SUMS_MOST
 *   SLOAD_READ   place (4), length (2)  -> the bytes, up to SLOAD_READ_MOST
 *   SLOAD_OPEN   part (1)               one may write there; it isn't whole from now on, and isn't started
 *   SLOAD_WRITE  place (4), a sector    erased, written, read again; nothing if it is there already
 *   SLOAD_CLOSE  part (1), its start address (4)    it is whole. The SID's start address is the one of its own
 *                                       vectors, in whose place the first sector has the loader's
 *   SLOAD_LEAVE                         the chip starts anew, after the answer; 0.7 s later if something was
 *                                       closed before: the SIDKick's LED is green then
 * Places are counted from the flash's beginning. Loader, notes and updater can't be written.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
	SLOAD_SECTOR = 4096, SLOAD_FLASH = 0x200000,
	SLOAD_AT_SID = 0, SLOAD_AT_SNES = 0x100000,
	SLOAD_AT_LOADER = 0x1F0000,
	SLOAD_AT_NOTES = 0x1F1000,      /* a sector each: the SID's, the SNES' */
	SLOAD_AT_UPDATER = 0x1F3000,    /* to the end, 52 KB */
};
#define SLOAD_XIP 0x10000000u           /* where the processor sees the flash */
#define SLOAD_ENTRY (SLOAD_XIP + SLOAD_AT_LOADER + 16u + 1u)   /* the loader's start, behind its name; Thumb */

enum sload_part { SLOAD_SID, SLOAD_SNES, SLOAD_PARTS };

/* A part is whole. Erased before anything of it changes, written when all is there */
struct sload_note { uint32_t magic, start, inverted, magic2; };
#define SLOAD_MAGIC 0x45544F4Eu         /* NOTE */
static inline bool sload_whole(const volatile struct sload_note *n)
{
	return n->magic == SLOAD_MAGIC && n->magic2 == ~SLOAD_MAGIC && n->start == ~n->inverted && n->start & 1;
}

enum { SLOAD_BEGIN = 0x10, SLOAD_MORE = 0x00, SLOAD_HEAD = 0xC3 };
enum sload_command {
	SLOAD_INFO = 'I', SLOAD_SUMS = 'S', SLOAD_READ = 'R', SLOAD_OPEN = 'O', SLOAD_WRITE = 'W', SLOAD_CLOSE = 'C', SLOAD_LEAVE = 'L'
};
enum sload_result {
	SLOAD_OK,
	SLOAD_UNKNOWN,                  /* no such command, or not its length */
	SLOAD_PLACE,                    /* not there */
	SLOAD_CLOSED,                   /* SLOAD_OPEN first */
	SLOAD_WRONG,                    /* with this the chip wouldn't start */
	SLOAD_BROKEN                    /* the flash isn't as written */
};
enum { SLOAD_MOST = 4 + SLOAD_SECTOR, SLOAD_READ_MOST = 1024, SLOAD_SUMS_MOST = 256 };
#define SLOAD_IDLE_US 10000000u
#define SLOAD_WAIT_US 1000000u          /* a sector is erased in 0.4 s at worst, and written in less than 0.1 */
#define SLOAD_VERSION 1

struct sload_info {
	uint8_t version, whole;         /* whole: bit 0 the SID, bit 1 the SNES */
	uint16_t sectors;               /* of the flash */
	uint32_t start[SLOAD_PARTS];    /* as the notes have them, or 0 */
};

static inline uint32_t sload_crc(uint32_t crc, const uint8_t *d, uint32_t n)     /* zlib's; 0 to begin with */
{
	static const uint32_t part[16] = {
		0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
		0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
	crc = ~crc;
	while (n--) {
		crc ^= *d++;
		crc = crc >> 4 ^ part[crc & 15];
		crc = crc >> 4 ^ part[crc & 15];
	}
	return ~crc;
}
