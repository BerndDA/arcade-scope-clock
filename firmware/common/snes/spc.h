/* The SNES' sound processor (SPC700) with its 64 KB; its registers at $F0-$FF go to spc_in and spc_out */
#pragma once

#include <stdint.h>

enum { PSW_C = 1, PSW_Z = 2, PSW_I = 4, PSW_H = 8, PSW_B = 0x10, PSW_P = 0x20, PSW_V = 0x40, PSW_N = 0x80 };

struct spc {
	int32_t cyc;             /* cycles left, 1.024 MHz */
	uint32_t a, x, y, sp, pc, p;
	uint32_t ib;             /* (inside spc_run: the flags I, B) */
	uint8_t *ram;            /* 64 KB; the boot ROM in it as long as it is visible */
	uint8_t under[64];       /* what lies under the boot ROM */
	uint32_t rom;            /* it is visible */
};

/* With SPC_DIRTY: which lines of 32 bytes of the RAM were written, a bit each; the reader clears them */
extern uint32_t spc_dirty[64];

/* Runs until the cycles are used up, at least one instruction */
void spc_run(struct spc *s);

uint32_t spc_in(struct spc *s, uint32_t adr);
void spc_out(struct spc *s, uint32_t adr, uint32_t v);
