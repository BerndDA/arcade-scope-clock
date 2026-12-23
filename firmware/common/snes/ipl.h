/*
 * A boot ROM for the console's sound side, our own: the 64 bytes at $FFC0 that take the game's sound program from the
 * main processor. Only what the ports say to each other is the original's (it has to be): $AA $BB for ready, $CC begins,
 * address and kind of a block, then a byte a count, a jump at last. For where the original isn't at hand (the browser).
 * The sound memory is taken to be zeros already (con_reset).
 */
#pragma once
#include <stdint.h>

static const uint8_t con_own_ipl[64] = {
	0xCD, 0xEF,             /* FFC0        mov x, #$EF */
	0xBD,                   /*             mov sp, x */
	0x8F, 0xBB, 0xF5,       /*             mov $F5, #$BB */
	0x8F, 0xAA, 0xF4,       /*             mov $F4, #$AA */
	0x78, 0xCC, 0xF4,       /* FFC9 begin: cmp $F4, #$CC */
	0xD0, 0xFB,             /*             bne begin */
	0xBA, 0xF6,             /* FFCE block: movw ya, $F6     where to */
	0xDA, 0x00,             /*             movw $00, ya */
	0xE4, 0xF4,             /*             mov a, $F4 */
	0xF8, 0xF5,             /*             mov x, $F5       0: jump there */
	0xC4, 0xF4,             /*             mov $F4, a       (leaves the flags) */
	0xF0, 0x1B,             /*             beq go */
	0xE4, 0xF4,             /* FFDA first: mov a, $F4       until the count is 0 */
	0xD0, 0xFC,             /*             bne first */
	0x8D, 0x00,             /*             mov y, #0 */
	0x7E, 0xF4,             /* FFE0 next:  cmp y, $F4 */
	0xF0, 0x04,             /*             beq take */
	0x10, 0xFA,             /*             bpl next         still the last count */
	0x2F, 0xE6,             /*             bra block        one skipped: the next block */
	0xE4, 0xF5,             /* FFE8 take:  mov a, $F5 */
	0xCB, 0xF4,             /*             mov $F4, y */
	0xD7, 0x00,             /*             mov [$00]+y, a */
	0xFC,                   /*             inc y */
	0xD0, 0xEF,             /*             bne next */
	0xAB, 0x01,             /*             inc $01 */
	0x2F, 0xEB,             /*             bra next */
	0x8D, 0x00,             /* FFF5 go:    mov y, #0        (x is 0) */
	0xE8, 0x00,             /*             mov a, #0 */
	0x1F, 0x00, 0x00,       /*             jmp [$0000+x] */
	0x00, 0x00,
	0xC0, 0xFF,             /* FFFE        where it begins */
};
