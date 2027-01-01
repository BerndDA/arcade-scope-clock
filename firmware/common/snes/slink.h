/*
 * The SNES' sound chip on a SIDKick pico (schip.c), told by the clock over the SID's bus: 32 addresses, 8 bits. The bus
 * brings nothing back; the SIDKick has a wire of its own for that (sback.h), and all works without it. Both ends, without hardware; test/link.c.
 *
 * Address: two bits say what the byte is, three count the writes, so that a lost or a doubled one is noticed
 * (up to six lost in a row). What was half told then is dropped, never put in the wrong place, and comes again: the
 * clock repeats four registers and three lines of the sound RAM each frame, all of them within 11 s.
 *   $00-$07  a register's number (0 to $7F), or a command ($80 on)
 *   $08-$0F  its value; a command's own number inverted
 *   $10-$17  sound RAM, a byte, and one further
 *   $18-$1F  where: a line of 32 bytes, 0 to 2047: line >> 6, then line & 63 | $40
 * The SIDKick's own firmware, should it still run, takes that for notes of a SID, but never for one of its commands
 * ($FA on to $D41F): no address byte is above $7F. $FC and then $F9 to $D41F, with which the clock starts that firmware
 * anew (sid_bus.c), leads back to it from here, too: the clock's own firmware needn't know about us.
 *
 * (Our firmware is the SID, too, since 2027: then it changes at the word alone, and back at $FC, $F9; ../../sidkick/src/sidplay.h.)
 * To get here: $FF and then $FB to $D41F start the whole chip anew (the other two only its firmware), and a loader (firmware/sidkick) looks at the bus
 * for a moment: S, N, E, S to $D419-$D41C, again and again, starts ours.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "schip.h"

enum { SLINK_RESET = 0x81, SLINK_BOOT = 0x83 };     /* commands: silent, its RAM empty; the boot mode for USB */
/* How loud all of it is, whatever it plays (songs and samples of sfile.h, too): SLINK_LOUD | 0 to 14 to $1F, in even steps, the loudest at its start. A
 * write of its own: it may come between any others, isn't counted, and no other one is like it. sback.h says what it has */
enum { SLINK_LOUD = 0xA0, SLINK_LOUDEST = 14 };
#define SLINK_WRITE_US 6                            /* a write on the bus, and a little */
#define SLINK_MOST 700                              /* writes for the RAM in a frame: 2.2 frames of them wait in the clock's queue (2048) */

/* The clock's end */
struct slink_tx {
	void (*out)(uint32_t us, uint8_t adr, uint8_t val);
	const uint8_t *aram;
	uint8_t reg[128];
	uint32_t known[4];              /* registers written so far */
	uint32_t todo[64];              /* the RAM's lines to be sent, a bit each */
	uint32_t held[64], before[2][64];       /* those that wait; those written in the last two frames */
	uint8_t seq, again_reg;
	uint8_t quick;                  /* frames with more lines repeated: slink_again */
	uint8_t strike;                 /* voices to start when the RAM is told */
	uint16_t line, again, at;       /* where it looks for the next; the one to repeat; bytes of it sent */
	bool busy;
	int32_t left;                   /* writes for the RAM in this frame */
	uint32_t next, gap;             /* the next one's time (us, 8 bits of fraction in part) */
	uint32_t part, last;
};
/* x: as the last one left it, or zero */
void slink_start(struct slink_tx *x, const uint8_t *aram, void (*out)(uint32_t us, uint8_t adr, uint8_t val), uint32_t us);
/* After it, in the middle of a game: the RAM's lines that aren't empty, and the registers, if there are any yet;
 * then the notes that are held (a bit each), from their beginning */
void slink_all(struct slink_tx *x, uint32_t us, const uint8_t dsp[128], uint8_t held);
/* Someone listens in from now on (the viewer's page): the whole RAM repeated in 3 s instead of 11, the registers in
 * half a second as always; who has it all already notices nothing */
void slink_again(struct slink_tx *x);
/* A frame begins at us and lasts so long. dirty: the RAM's lines written since the last one, a bit each; taken */
void slink_frame(struct slink_tx *x, uint32_t us, uint32_t lasts, uint32_t dirty[64]);
/* The game writes a register */
void slink_dsp(struct slink_tx *x, uint32_t us, uint8_t adr, uint8_t val);
/* What is due until then */
void slink_until(struct slink_tx *x, uint32_t us);
void slink_command(struct slink_tx *x, uint32_t us, uint8_t command);

/* The SIDKick's end */
enum slink_event { SLINK_NONE, SLINK_IS_RESET, SLINK_TO_BOOT, SLINK_TO_SID };
struct slink_rx {
	struct schip *chip;
	volatile uint8_t volume;        /* 0 to SLINK_LOUDEST: of all it plays */
	uint8_t seq, sel, page;
	bool begun, has_sel, has_page;
	uint8_t last_adr, last_val;
	uint32_t at;                    /* in the RAM; $10000: nowhere */
	uint32_t writes, gaps, doubled;
};
void slink_listen(struct slink_rx *r, struct schip *chip);
enum slink_event slink_heard(struct slink_rx *r, uint8_t adr, uint8_t val);

/* The loader's: a look at address and data (they stay on the lines between two writes). True: the word was said, four
 * letters, each unlike the one before */
static inline bool slink_said(const char *word, uint32_t *state, uint32_t adr, uint32_t val)
{
	const uint32_t n = *state;

	if (n && adr == 0x18 + n && val == (uint8_t)word[n - 1]) return false;      /* still the same */
	if (n < 4 && adr == 0x19 + n && val == (uint8_t)word[n]) return ++*state == 4;
	*state = adr == 0x19 && val == (uint8_t)word[0];
	return false;
}
static inline bool slink_word(uint32_t *state, uint32_t adr, uint32_t val) { return slink_said("SNES", state, adr, val); }
#define SLINK_UPDATER "UPDT"            /* another word: the updater (sload.h) */
#define SLINK_OWN "OWNS"                /* and one more: the SIDKick's own firmware, until the power goes or the SNES is wanted */
