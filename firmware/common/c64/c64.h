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
#ifdef C64_GAME
/*
 * C64_GAME: a whole game, from the state of a machine that has loaded it (simulator/tools/orbit-game/
 * reference.py takes one from VICE). On top of what the music needs: the VIC-II's registers, the cycles it
 * takes from the CPU (characters, sprites), sprites touching each other ($D01E), a joystick in port 2.
 * No picture: c64_on_line() tells the caller when the beam starts a line, to look at the memory and the
 * registers as the VIC-II would. Not there: the disk
 * and the KERNAL's routines (each returns at once) but GETIN, unless c64_game_roms() has them.
 */
struct c64_cia_state {
	uint16_t timer[2], latch[2];
	uint8_t pra, ddra, mask, cr[2], pad[3];
};
struct c64_state {            /* little endian; the 64 KB of RAM follow it in the file */
	char magic[8];            /* "C64GAME2" */
	uint16_t pc, line;        /* line, cycle: where the beam is */
	uint8_t a, x, y, sp, p, cycle, vic_flags, pad;
	uint8_t vic[0x30];
	struct c64_cia_state cia[2];
	uint8_t sid[0x20];
	uint8_t colour[0x400];    /* $D800: games keep notes there (a block that is used up) */
};
enum { C64_UP = 1, C64_DOWN = 2, C64_LEFT = 4, C64_RIGHT = 8, C64_FIRE = 16 };

/* After c64_reset() and loading the RAM (with $00 and $01 as the CPU sees them): true if it is a state */
bool c64_game_start(const struct c64_state *st);
/*
 * The C64's own ROMs, for a game that calls their routines (FROGGER, compiled BASIC): 16 KB, BASIC's then the
 * KERNAL's, read where they are. After c64_reset(), which goes back to our stubs. The ROMs are Commodore's: not here.
 */
#define C64_ROMS_SIZE 0x4000
void c64_game_roms(const uint8_t *basic_kernal);
/* The joystick in port 1 (BOULDER DASH), not 2; the keys c64_keys() presses aren't seen then. Until c64_reset() */
void c64_game_port_1(void);
/* Look for sprites touching the background, too ($D01F: THRUST's ship and the rock); without it that reads 0. It
   takes time only a game that reads it should pay. Until c64_reset() */
void c64_game_ground(void);
/* One frame's time with the joystick so; false if the CPU has stopped */
bool c64_game_frame(uint8_t joystick);
void c64_on_line(void (*fn)(int line));
void c64_key(uint8_t petscii); /* typed: what GETIN gets next */
/* Keys of the keyboard's column 7, for a program that reads the keyboard itself: those down now */
enum { C64_KEY_1 = 0x01, C64_KEY_2 = 0x08, C64_KEY_SPACE = 0x10, C64_KEY_RUN_STOP = 0x80 };
void c64_keys(uint8_t down);
/* Any key: its column * 8 + its row in the keyboard's matrix, as the KERNAL numbers them ($CB) */
void c64_key_down(int key, bool down);
uint8_t c64_vic(int reg);     /* as the program wrote it, no side effects */
uint8_t c64_vic_bank(void);   /* $DD00, bits 0 and 1 */
const uint8_t *c64_colours(void);   /* $D800: 1,000 characters' colours */
int c64_sprite(int i);        /* in c64_on_line(): which of its rows, 0..20, this line shows of sprite i; -1: none */

#ifdef C64_GAME_BOOT
/*
 * C64_GAME_BOOT: start a program as LOAD and RUN would, without any ROM: prg is the file with its load
 * address ($0801) and a SYS in its BASIC line. Unpackers that end in BASIC's RUN work, loading more from
 * the disk doesn't. Then c64_game_frame() as ever. false: not such a program.
 */
bool c64_game_boot(const uint8_t *prg, uint32_t len);
void c64_space(bool down);                /* the space bar: c64_keys() with it alone */
/* The machine now, between two frames, for c64_game_start(); its RAM is c64_reset()'s */
void c64_game_save(struct c64_state *st);
#endif
#endif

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
