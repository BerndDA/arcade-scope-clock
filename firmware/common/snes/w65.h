/* The SNES' processor (65816), fast enough for the clock's Pico: memory by pages of 8 KB, read and written in
 * place; what isn't memory goes to w65_in and w65_out. Cycles are the console's master cycles, close but not exact. */
#pragma once

#include <stdint.h>

#define W65_PAGES (2048 + 8)   /* 24 bits of address, and an index beyond them */

enum { W65_C = 1, W65_Z = 2, W65_I = 4, W65_D = 8, W65_X = 0x10, W65_M = 0x20, W65_V = 0x40, W65_N = 0x80 };

struct w65 {
	int32_t cyc;             /* cycles left; w65_in and w65_out may change it (a DMA, a new event) */
	uint32_t a, x, y, s, d;
	uint32_t db, k;          /* the banks, << 16 */
	uint32_t pc;
	uint32_t p;              /* the flags */
	uint32_t irq, nmi;       /* wanted */
	uint32_t e, waiting;
	uint32_t dec;            /* (inside w65_run: the decimal flag) */
	uint32_t idle;           /* cycles waited, counting on: left out in one go */
	uint8_t *ram;            /* the console's 128 KB */
	/* A page's memory less its address, 0: none */
	uintptr_t rd[W65_PAGES], wr[W65_PAGES];
};

/* Runs until the cycles are used up (at least one instruction), WAI or an interrupt taken in */
void w65_run(struct w65 *s);
void w65_reset(struct w65 *s);

uint32_t w65_in(struct w65 *s, uint32_t adr);
void w65_out(struct w65 *s, uint32_t adr, uint32_t v);
