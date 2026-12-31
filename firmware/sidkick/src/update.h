/* The updater's rules, without hardware: packets in, the flash changed, answers out (../../common/snes/sload.h) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "pulse.h"
#include "sload.h"

/* The chip's, or the test's */
struct update_chip {
	const uint8_t *flash;                                   /* read here */
	void (*erase)(uint32_t at);                             /* a sector */
	void (*program)(uint32_t at, const uint8_t page[256]);
	void (*say)(const uint8_t *b, uint32_t n);
};
struct update {
	const struct update_chip *chip;
	uint32_t n;                     /* bytes of the packet so far; 0: none has begun */
	uint8_t was;                    /* the last write to $1F */
	enum { STAY, LEAVE, AT_ONCE } leave;    /* start the chip anew: by command, or as the clock starts any of them */
	volatile enum pulse light;      /* the LED's */
	uint8_t in[4 + SLOAD_MOST + 4], out[6 + SLOAD_READ_MOST + 4];
};
void update_start(struct update *u, const struct update_chip *chip);
/* A write came. True: it was a packet's last, and it is answered */
bool update_heard(struct update *u, uint8_t adr, uint8_t val);
bool update_sid(const struct update *u);        /* there is a SID to start */
