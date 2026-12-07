/*
 * NMOS 6502 core with the stable undocumented opcodes, enough for C64 music
 * players. Memory goes through c64_read() / c64_write(), which the C64
 * environment (c64.c) provides.
 */
#pragma once

#include <stdint.h>

enum {
	FLAG_C = 0x01,
	FLAG_Z = 0x02,
	FLAG_I = 0x04,
	FLAG_D = 0x08,
	FLAG_B = 0x10,
	FLAG_U = 0x20,
	FLAG_V = 0x40,
	FLAG_N = 0x80,
};

struct cpu6502 {
	uint16_t pc;
	uint8_t a, x, y, sp, p;
	uint8_t jammed;   /* hit a KIL/JAM opcode */
	uint32_t cycles;  /* running total */
};

uint8_t c64_read(uint16_t addr);
void c64_write(uint16_t addr, uint8_t val);

/* Execute one instruction; returns its cycle count. */
int cpu_step(struct cpu6502 *c);

void cpu_push(struct cpu6502 *c, uint8_t v);
