/*
 * Just enough of a C64 to run PSID/RSID music: 64 KB RAM, the $01 banking,
 * a stub KERNAL (IRQ entry and exit), a raster counter and CIA 1 timer A
 * for the play rate. SID writes come out through sid_out(), with the clock
 * difference between the tune (PAL/NTSC) and our 1 MHz PHI2 corrected.
 *
 * Portable C, no Zephyr: the host test in test/ builds it too.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef C64_OUT_CLOCK_HZ
#define C64_OUT_CLOCK_HZ 1000000u /* PHI2 we generate (the controller's SIDKick build: 986842u) */
#endif
#define C64_HEADER_MAX   (0x7c + 2) /* header plus the optional load address */

struct sid_tune {
	char name[33], author[33], released[33];
	bool rsid;
	uint16_t version;
	uint16_t load, init, play;
	uint32_t data_offset;       /* in the file, after the load address */
	uint32_t data_len;          /* bytes to load, clipped at $FFFF */
	uint16_t songs, start_song; /* 1-based */
	uint32_t speed;
	uint16_t flags;
};

/*
 * Parse and validate a .sid header. hdr holds the first hdr_len bytes of the
 * file (C64_HEADER_MAX is enough), file_len is the whole file's size.
 * Returns 0 or a negative error.
 */
int sid_parse(const uint8_t *hdr, size_t hdr_len, size_t file_len, struct sid_tune *t);
const char *sid_strerror(int err);

/*
 * Reset the machine to its power-on state and return its 64 KB RAM: copy
 * data_len bytes from data_offset in the file to RAM + load (or use
 * c64_load()), then call c64_start(). With C64_PAGED it returns NULL: use
 * c64_load().
 */
uint8_t *c64_reset(void);

/* Copy len bytes into RAM at addr (stops at $FFFF); may be called in pieces */
void c64_load(uint16_t addr, const uint8_t *data, uint32_t len);

#ifdef C64_PAGED
/*
 * C64_PAGED: RAM in 256-byte pages, for platforms without 64 KB to spare.
 * alloc returns a page (or NULL when the platform has none left), release
 * takes it back; c64_reset() releases all. A tune that wants more pages than
 * it gets runs on with writes missing: c64_pages_short() says so.
 */
void c64_set_pager(uint8_t *(*alloc)(void), void (*release)(uint8_t *));
int c64_pages_used(void);
bool c64_pages_short(void);
#endif

/* Run the loaded tune's init for song (1-based). */
int c64_start(const struct sid_tune *t, int song);

/* Run one call of the play routine (or the installed IRQ handler). */
int c64_play(void);

/* Cycles between play calls (tune clock), set by c64_start(). */
uint32_t c64_period_cycles(void);
/* Tune clock in Hz: 985248 (PAL) or 1022727 (NTSC). */
uint32_t c64_clock_hz(void);
/* Where the CPU is: after a failed init or play, where it got stuck. */
uint16_t c64_pc(void);
/* Human-readable play mode, for the log. */
const char *c64_mode_name(void);
/* The SID registers as the tune last wrote them (before any rescaling), for a picture */
const uint8_t *c64_sid_regs(void);

/*
 * Provided by the platform: write SID register reg (0..0x18), at cycle
 * cycles after the start of the current init/play call (tune clock).
 */
void sid_out(uint8_t reg, uint8_t val, uint32_t cycle);

#ifdef C64_SID_IN
/*
 * Provided by the platform when it can read the SID (the simulator; the SID
 * board can't): register reg (0..0x1f) at cycle, counted like sid_out().
 */
uint8_t sid_in(uint8_t reg, uint32_t cycle);
#endif
