/*
 * NMOS 6502 interpreter: one flat switch over all 256 opcodes, including the
 * stable undocumented ones. Read-modify-write instructions write
 * the old value back before the new one, as the real chip does: INC $D019
 * acknowledges a raster interrupt that way.
 */
#include "cpu6502.h"

#include <stdbool.h>

static const uint8_t base_cycles[256] = {
	7, 6, 2, 8, 3, 3, 5, 5, 3, 2, 2, 2, 4, 4, 6, 6, /* 0x */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* 1x */
	6, 6, 2, 8, 3, 3, 5, 5, 4, 2, 2, 2, 4, 4, 6, 6, /* 2x */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* 3x */
	6, 6, 2, 8, 3, 3, 5, 5, 3, 2, 2, 2, 3, 4, 6, 6, /* 4x */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* 5x */
	6, 6, 2, 8, 3, 3, 5, 5, 4, 2, 2, 2, 5, 4, 6, 6, /* 6x */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* 7x */
	2, 6, 2, 6, 3, 3, 3, 3, 2, 2, 2, 2, 4, 4, 4, 4, /* 8x */
	2, 6, 2, 6, 4, 4, 4, 4, 2, 5, 2, 5, 5, 5, 5, 5, /* 9x */
	2, 6, 2, 6, 3, 3, 3, 3, 2, 2, 2, 2, 4, 4, 4, 4, /* Ax */
	2, 5, 2, 5, 4, 4, 4, 4, 2, 4, 2, 4, 4, 4, 4, 4, /* Bx */
	2, 6, 2, 8, 3, 3, 5, 5, 2, 2, 2, 2, 4, 4, 6, 6, /* Cx */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* Dx */
	2, 6, 2, 8, 3, 3, 5, 5, 2, 2, 2, 2, 4, 4, 6, 6, /* Ex */
	2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, /* Fx */
};

/* c64.c includes this file and points these at its inline memory functions */
#ifdef CPU_RD
#define RD(a)    CPU_RD(a)
#define WR(a, v) CPU_WR((a), (v))
#else
#define RD(a)    c64_read(a)
#define WR(a, v) c64_write((a), (v))
#endif

static inline uint8_t fetch(struct cpu6502 *c)
{
	return RD(c->pc++);
}

static inline uint16_t fetch16(struct cpu6502 *c)
{
	uint16_t lo = fetch(c);

	return lo | ((uint16_t)fetch(c) << 8);
}

/* Read for a read-modify-write: the chip writes the unmodified value back first */
static inline uint8_t rmw_read(uint16_t addr)
{
	uint8_t v = RD(addr);

	WR(addr, v);
	return v;
}

static inline void setnz(struct cpu6502 *c, uint8_t v)
{
	c->p = (c->p & ~(FLAG_N | FLAG_Z)) | (v & FLAG_N) | (v ? 0 : FLAG_Z);
}

static inline void setc(struct cpu6502 *c, bool on)
{
	c->p = on ? (c->p | FLAG_C) : (c->p & ~FLAG_C);
}

void cpu_push(struct cpu6502 *c, uint8_t v)
{
	WR(0x100 | c->sp, v);
	c->sp--;
}

static inline uint8_t pull(struct cpu6502 *c)
{
	c->sp++;
	return RD(0x100 | c->sp);
}

/* ------------------------------------------------------------- ALU */

static void adc(struct cpu6502 *c, uint8_t v)
{
	unsigned a = c->a, carry = c->p & FLAG_C;
	unsigned bin = a + v + carry;

	if (c->p & FLAG_D) {
		unsigned lo = (a & 0x0f) + (v & 0x0f) + carry;
		unsigned hi;

		if (lo > 9) {
			lo += 6;
		}
		hi = (a >> 4) + (v >> 4) + (lo > 0x0f);
		/* NMOS: Z from the binary sum, N and V from the high nibble */
		c->p &= ~(FLAG_N | FLAG_Z | FLAG_V | FLAG_C);
		if ((bin & 0xff) == 0) {
			c->p |= FLAG_Z;
		}
		if (hi & 0x08) {
			c->p |= FLAG_N;
		}
		if (~(a ^ v) & (a ^ (hi << 4)) & 0x80) {
			c->p |= FLAG_V;
		}
		if (hi > 9) {
			hi += 6;
		}
		if (hi > 0x0f) {
			c->p |= FLAG_C;
		}
		c->a = ((hi << 4) | (lo & 0x0f)) & 0xff;
	} else {
		c->p &= ~(FLAG_V | FLAG_C);
		if (bin > 0xff) {
			c->p |= FLAG_C;
		}
		if (~(a ^ v) & (a ^ bin) & 0x80) {
			c->p |= FLAG_V;
		}
		c->a = bin & 0xff;
		setnz(c, c->a);
	}
}

static void sbc(struct cpu6502 *c, uint8_t v)
{
	unsigned a = c->a, borrow = (c->p & FLAG_C) ? 0 : 1;
	unsigned bin = a - v - borrow;

	/* NMOS: all flags come from the binary result */
	c->p &= ~(FLAG_V | FLAG_C);
	if (bin < 0x100) {
		c->p |= FLAG_C;
	}
	if ((a ^ v) & (a ^ bin) & 0x80) {
		c->p |= FLAG_V;
	}
	setnz(c, bin & 0xff);

	if (c->p & FLAG_D) {
		unsigned lo = (a & 0x0f) - (v & 0x0f) - borrow;
		unsigned hi = (a >> 4) - (v >> 4);

		if (lo & 0x10) {
			lo -= 6;
			hi--;
		}
		if (hi & 0x10) {
			hi -= 6;
		}
		c->a = ((hi << 4) | (lo & 0x0f)) & 0xff;
	} else {
		c->a = bin & 0xff;
	}
}

static void cmp(struct cpu6502 *c, uint8_t r, uint8_t v)
{
	setc(c, r >= v);
	setnz(c, (uint8_t)(r - v));
}

static uint8_t asl(struct cpu6502 *c, uint8_t v)
{
	setc(c, v & 0x80);
	v <<= 1;
	setnz(c, v);
	return v;
}

static uint8_t lsr(struct cpu6502 *c, uint8_t v)
{
	setc(c, v & 0x01);
	v >>= 1;
	setnz(c, v);
	return v;
}

static uint8_t rol(struct cpu6502 *c, uint8_t v)
{
	uint8_t r = (v << 1) | (c->p & FLAG_C);

	setc(c, v & 0x80);
	setnz(c, r);
	return r;
}

static uint8_t ror(struct cpu6502 *c, uint8_t v)
{
	uint8_t r = (v >> 1) | ((c->p & FLAG_C) << 7);

	setc(c, v & 0x01);
	setnz(c, r);
	return r;
}

/* ---------------------------------------------------------- execute */

/*
 * One flat switch, one case per opcode, with the addressing inlined: on a
 * Cortex-M4 every extra dispatch costs, and this is the hot loop.
 */

/* Addressing: set addr; the read forms add a cycle on a page crossing */
#define PAGE(b, a) cyc += (((b) ^ (a)) >> 8) & 1

#define M_IMM  addr = c->pc++
#define M_ZP   addr = fetch(c)
#define M_ZPX  addr = (uint8_t)(fetch(c) + c->x)
#define M_ZPY  addr = (uint8_t)(fetch(c) + c->y)
#define M_ABS  addr = fetch16(c)
#define M_ABX  { uint16_t b_ = fetch16(c); addr = b_ + c->x; PAGE(b_, addr); }
#define M_ABY  { uint16_t b_ = fetch16(c); addr = b_ + c->y; PAGE(b_, addr); }
#define M_ABXW addr = fetch16(c) + c->x
#define M_ABYW addr = fetch16(c) + c->y
#define M_IZX  { uint8_t z_ = fetch(c) + c->x; addr = RD(z_) | (RD((uint8_t)(z_ + 1)) << 8); }
#define M_IZY  { uint8_t z_ = fetch(c); uint16_t b_ = RD(z_) | (RD((uint8_t)(z_ + 1)) << 8); \
		 addr = b_ + c->y; PAGE(b_, addr); }
#define M_IZYW { uint8_t z_ = fetch(c); uint16_t b_ = RD(z_) | (RD((uint8_t)(z_ + 1)) << 8); \
		 addr = b_ + c->y; }

#define OP(code, mode, body) case code: M_##mode; body; break;
#define IMP(code, body)      case code: body; break;

/* Operations on addr */
#define LDA c->a = RD(addr); setnz(c, c->a)
#define LDX c->x = RD(addr); setnz(c, c->x)
#define LDY c->y = RD(addr); setnz(c, c->y)
#define LAX c->a = c->x = RD(addr); setnz(c, c->a)
#define STA WR(addr, c->a)
#define STX WR(addr, c->x)
#define STY WR(addr, c->y)
#define SAX WR(addr, c->a & c->x)
#define ORA c->a |= RD(addr); setnz(c, c->a)
#define AND c->a &= RD(addr); setnz(c, c->a)
#define EOR c->a ^= RD(addr); setnz(c, c->a)
#define ADC adc(c, RD(addr))
#define SBC sbc(c, RD(addr))
#define CMP cmp(c, c->a, RD(addr))
#define CPX cmp(c, c->x, RD(addr))
#define CPY cmp(c, c->y, RD(addr))
#define BIT v = RD(addr); \
	c->p = (c->p & ~(FLAG_N | FLAG_V | FLAG_Z)) | (v & (FLAG_N | FLAG_V)) | ((c->a & v) ? 0 : FLAG_Z)
#define NOPR (void)RD(addr)
/* Read-modify-write, with the chip's write-back of the old value */
#define ASL WR(addr, asl(c, rmw_read(addr)))
#define LSR WR(addr, lsr(c, rmw_read(addr)))
#define ROL WR(addr, rol(c, rmw_read(addr)))
#define ROR WR(addr, ror(c, rmw_read(addr)))
#define INC v = rmw_read(addr) + 1; WR(addr, v); setnz(c, v)
#define DEC v = rmw_read(addr) - 1; WR(addr, v); setnz(c, v)
#define SLO v = asl(c, rmw_read(addr)); WR(addr, v); c->a |= v; setnz(c, c->a)
#define RLA v = rol(c, rmw_read(addr)); WR(addr, v); c->a &= v; setnz(c, c->a)
#define SRE v = lsr(c, rmw_read(addr)); WR(addr, v); c->a ^= v; setnz(c, c->a)
#define RRA v = ror(c, rmw_read(addr)); WR(addr, v); adc(c, v)
#define DCP v = rmw_read(addr) - 1; WR(addr, v); cmp(c, c->a, v)
#define ISC v = rmw_read(addr) + 1; WR(addr, v); sbc(c, v)
/* Unstable stores: value AND (high byte of the address + 1) */
#define HI1 ((addr >> 8) + 1)
#define SHA WR(addr, c->a & c->x & HI1)
#define SHX WR(addr, c->x & HI1)
#define SHY WR(addr, c->y & HI1)
#define TAS c->sp = c->a & c->x; WR(addr, c->sp & HI1)
#define LAS c->a = c->x = c->sp = RD(addr) & c->sp; setnz(c, c->a)

#define BRANCH(cond) { int8_t off_ = (int8_t)fetch(c); \
	if (cond) { uint16_t d_ = c->pc + off_; cyc += 1 + (((d_ ^ c->pc) >> 8) & 1); c->pc = d_; } }

/* c64.c builds an always-inlined copy for its run loops; see there */
#ifndef CPU_STEP_NAME
#define CPU_STEP_NAME cpu_step
#define CPU_STEP_ATTR
#endif

CPU_STEP_ATTR int CPU_STEP_NAME(struct cpu6502 *c)
{
	uint8_t op = fetch(c);
	int cyc = base_cycles[op];
	uint16_t addr;
	uint8_t v;

	switch (op) {
	/* Loads and stores */
	OP(0xa9, IMM, LDA) OP(0xa5, ZP, LDA) OP(0xb5, ZPX, LDA) OP(0xad, ABS, LDA)
	OP(0xbd, ABX, LDA) OP(0xb9, ABY, LDA) OP(0xa1, IZX, LDA) OP(0xb1, IZY, LDA)
	OP(0xa2, IMM, LDX) OP(0xa6, ZP, LDX) OP(0xb6, ZPY, LDX) OP(0xae, ABS, LDX) OP(0xbe, ABY, LDX)
	OP(0xa0, IMM, LDY) OP(0xa4, ZP, LDY) OP(0xb4, ZPX, LDY) OP(0xac, ABS, LDY) OP(0xbc, ABX, LDY)
	OP(0x85, ZP, STA) OP(0x95, ZPX, STA) OP(0x8d, ABS, STA) OP(0x9d, ABXW, STA)
	OP(0x99, ABYW, STA) OP(0x81, IZX, STA) OP(0x91, IZYW, STA)
	OP(0x86, ZP, STX) OP(0x96, ZPY, STX) OP(0x8e, ABS, STX)
	OP(0x84, ZP, STY) OP(0x94, ZPX, STY) OP(0x8c, ABS, STY)

	/* Arithmetic and logic */
	OP(0x09, IMM, ORA) OP(0x05, ZP, ORA) OP(0x15, ZPX, ORA) OP(0x0d, ABS, ORA)
	OP(0x1d, ABX, ORA) OP(0x19, ABY, ORA) OP(0x01, IZX, ORA) OP(0x11, IZY, ORA)
	OP(0x29, IMM, AND) OP(0x25, ZP, AND) OP(0x35, ZPX, AND) OP(0x2d, ABS, AND)
	OP(0x3d, ABX, AND) OP(0x39, ABY, AND) OP(0x21, IZX, AND) OP(0x31, IZY, AND)
	OP(0x49, IMM, EOR) OP(0x45, ZP, EOR) OP(0x55, ZPX, EOR) OP(0x4d, ABS, EOR)
	OP(0x5d, ABX, EOR) OP(0x59, ABY, EOR) OP(0x41, IZX, EOR) OP(0x51, IZY, EOR)
	OP(0x69, IMM, ADC) OP(0x65, ZP, ADC) OP(0x75, ZPX, ADC) OP(0x6d, ABS, ADC)
	OP(0x7d, ABX, ADC) OP(0x79, ABY, ADC) OP(0x61, IZX, ADC) OP(0x71, IZY, ADC)
	OP(0xe9, IMM, SBC) OP(0xe5, ZP, SBC) OP(0xf5, ZPX, SBC) OP(0xed, ABS, SBC)
	OP(0xfd, ABX, SBC) OP(0xf9, ABY, SBC) OP(0xe1, IZX, SBC) OP(0xf1, IZY, SBC)
	OP(0xeb, IMM, SBC) /* undocumented copy */
	OP(0xc9, IMM, CMP) OP(0xc5, ZP, CMP) OP(0xd5, ZPX, CMP) OP(0xcd, ABS, CMP)
	OP(0xdd, ABX, CMP) OP(0xd9, ABY, CMP) OP(0xc1, IZX, CMP) OP(0xd1, IZY, CMP)
	OP(0xe0, IMM, CPX) OP(0xe4, ZP, CPX) OP(0xec, ABS, CPX)
	OP(0xc0, IMM, CPY) OP(0xc4, ZP, CPY) OP(0xcc, ABS, CPY)
	OP(0x24, ZP, BIT) OP(0x2c, ABS, BIT)

	/* Read-modify-write */
	IMP(0x0a, c->a = asl(c, c->a)) OP(0x06, ZP, ASL) OP(0x16, ZPX, ASL) OP(0x0e, ABS, ASL) OP(0x1e, ABXW, ASL)
	IMP(0x4a, c->a = lsr(c, c->a)) OP(0x46, ZP, LSR) OP(0x56, ZPX, LSR) OP(0x4e, ABS, LSR) OP(0x5e, ABXW, LSR)
	IMP(0x2a, c->a = rol(c, c->a)) OP(0x26, ZP, ROL) OP(0x36, ZPX, ROL) OP(0x2e, ABS, ROL) OP(0x3e, ABXW, ROL)
	IMP(0x6a, c->a = ror(c, c->a)) OP(0x66, ZP, ROR) OP(0x76, ZPX, ROR) OP(0x6e, ABS, ROR) OP(0x7e, ABXW, ROR)
	OP(0xe6, ZP, INC) OP(0xf6, ZPX, INC) OP(0xee, ABS, INC) OP(0xfe, ABXW, INC)
	OP(0xc6, ZP, DEC) OP(0xd6, ZPX, DEC) OP(0xce, ABS, DEC) OP(0xde, ABXW, DEC)

	/* Registers and flags */
	IMP(0xaa, c->x = c->a; setnz(c, c->x))
	IMP(0xa8, c->y = c->a; setnz(c, c->y))
	IMP(0x8a, c->a = c->x; setnz(c, c->a))
	IMP(0x98, c->a = c->y; setnz(c, c->a))
	IMP(0xba, c->x = c->sp; setnz(c, c->x))
	IMP(0x9a, c->sp = c->x)
	IMP(0xe8, c->x++; setnz(c, c->x))
	IMP(0xc8, c->y++; setnz(c, c->y))
	IMP(0xca, c->x--; setnz(c, c->x))
	IMP(0x88, c->y--; setnz(c, c->y))
	IMP(0x18, c->p &= ~FLAG_C) IMP(0x38, c->p |= FLAG_C)
	IMP(0x58, c->p &= ~FLAG_I) IMP(0x78, c->p |= FLAG_I)
	IMP(0xd8, c->p &= ~FLAG_D) IMP(0xf8, c->p |= FLAG_D)
	IMP(0xb8, c->p &= ~FLAG_V)

	/* Stack */
	IMP(0x48, cpu_push(c, c->a))
	IMP(0x08, cpu_push(c, c->p | FLAG_B | FLAG_U))
	IMP(0x68, c->a = pull(c); setnz(c, c->a))
	IMP(0x28, c->p = (pull(c) & ~FLAG_B) | FLAG_U)

	/* Branches */
	IMP(0x10, BRANCH(!(c->p & FLAG_N))) IMP(0x30, BRANCH(c->p & FLAG_N))
	IMP(0x50, BRANCH(!(c->p & FLAG_V))) IMP(0x70, BRANCH(c->p & FLAG_V))
	IMP(0x90, BRANCH(!(c->p & FLAG_C))) IMP(0xb0, BRANCH(c->p & FLAG_C))
	IMP(0xd0, BRANCH(!(c->p & FLAG_Z))) IMP(0xf0, BRANCH(c->p & FLAG_Z))

	/* Jumps and interrupts */
	case 0x4c: /* JMP abs */
		c->pc = fetch16(c);
		break;
	case 0x6c: /* JMP (ind), with the page-wrap bug */
		addr = fetch16(c);
		c->pc = RD(addr) | (RD((addr & 0xff00) | ((addr + 1) & 0xff)) << 8);
		break;
	case 0x20: /* JSR */
		addr = fetch16(c);
		c->pc--;
		cpu_push(c, c->pc >> 8);
		cpu_push(c, c->pc & 0xff);
		c->pc = addr;
		break;
	case 0x60: /* RTS */
		c->pc = pull(c);
		c->pc |= pull(c) << 8;
		c->pc++;
		break;
	case 0x40: /* RTI */
		c->p = (pull(c) & ~FLAG_B) | FLAG_U;
		c->pc = pull(c);
		c->pc |= pull(c) << 8;
		break;
	case 0x00: /* BRK */
		c->pc++;
		cpu_push(c, c->pc >> 8);
		cpu_push(c, c->pc & 0xff);
		cpu_push(c, c->p | FLAG_B | FLAG_U);
		c->p |= FLAG_I;
		c->pc = RD(0xfffe) | (RD(0xffff) << 8);
		break;

	/* Undocumented read-modify-write combinations */
	OP(0x07, ZP, SLO) OP(0x17, ZPX, SLO) OP(0x0f, ABS, SLO) OP(0x1f, ABXW, SLO)
	OP(0x1b, ABYW, SLO) OP(0x03, IZX, SLO) OP(0x13, IZYW, SLO)
	OP(0x27, ZP, RLA) OP(0x37, ZPX, RLA) OP(0x2f, ABS, RLA) OP(0x3f, ABXW, RLA)
	OP(0x3b, ABYW, RLA) OP(0x23, IZX, RLA) OP(0x33, IZYW, RLA)
	OP(0x47, ZP, SRE) OP(0x57, ZPX, SRE) OP(0x4f, ABS, SRE) OP(0x5f, ABXW, SRE)
	OP(0x5b, ABYW, SRE) OP(0x43, IZX, SRE) OP(0x53, IZYW, SRE)
	OP(0x67, ZP, RRA) OP(0x77, ZPX, RRA) OP(0x6f, ABS, RRA) OP(0x7f, ABXW, RRA)
	OP(0x7b, ABYW, RRA) OP(0x63, IZX, RRA) OP(0x73, IZYW, RRA)
	OP(0xc7, ZP, DCP) OP(0xd7, ZPX, DCP) OP(0xcf, ABS, DCP) OP(0xdf, ABXW, DCP)
	OP(0xdb, ABYW, DCP) OP(0xc3, IZX, DCP) OP(0xd3, IZYW, DCP)
	OP(0xe7, ZP, ISC) OP(0xf7, ZPX, ISC) OP(0xef, ABS, ISC) OP(0xff, ABXW, ISC)
	OP(0xfb, ABYW, ISC) OP(0xe3, IZX, ISC) OP(0xf3, IZYW, ISC)

	/* Undocumented loads and stores */
	OP(0x87, ZP, SAX) OP(0x97, ZPY, SAX) OP(0x8f, ABS, SAX) OP(0x83, IZX, SAX)
	OP(0xa7, ZP, LAX) OP(0xb7, ZPY, LAX) OP(0xaf, ABS, LAX) OP(0xbf, ABY, LAX)
	OP(0xa3, IZX, LAX) OP(0xb3, IZY, LAX)
	OP(0x93, IZYW, SHA) OP(0x9f, ABYW, SHA) OP(0x9e, ABYW, SHX) OP(0x9c, ABXW, SHY)
	OP(0x9b, ABYW, TAS) OP(0xbb, ABY, LAS)

	/* Undocumented immediates */
	case 0x0b: case 0x2b: /* ANC */
		c->a &= fetch(c);
		setnz(c, c->a);
		setc(c, c->a & 0x80);
		break;
	case 0x4b: /* ALR */
		c->a = lsr(c, c->a & fetch(c));
		break;
	case 0x6b: /* ARR */
		c->a &= fetch(c);
		c->a = (c->a >> 1) | ((c->p & FLAG_C) << 7);
		setnz(c, c->a);
		setc(c, c->a & 0x40);
		c->p = (((c->a >> 6) ^ (c->a >> 5)) & 1) ? (c->p | FLAG_V) : (c->p & ~FLAG_V);
		break;
	case 0x8b: /* XAA (unstable) */
		c->a = (c->a | 0xee) & c->x & fetch(c);
		setnz(c, c->a);
		break;
	case 0xab: /* LXA (unstable) */
		c->a = c->x = (c->a | 0xee) & fetch(c);
		setnz(c, c->a);
		break;
	case 0xcb: { /* SBX */
		uint8_t ax = c->a & c->x, m = fetch(c);

		setc(c, ax >= m);
		c->x = ax - m;
		setnz(c, c->x);
		break;
	}

	/* NOPs, documented and not */
	case 0xea: case 0x1a: case 0x3a: case 0x5a: case 0x7a: case 0xda: case 0xfa:
		break;
	case 0x80: case 0x82: case 0x89: case 0xc2: case 0xe2:
		c->pc++;
		break;
	OP(0x04, ZP, NOPR) OP(0x44, ZP, NOPR) OP(0x64, ZP, NOPR)
	OP(0x14, ZPX, NOPR) OP(0x34, ZPX, NOPR) OP(0x54, ZPX, NOPR)
	OP(0x74, ZPX, NOPR) OP(0xd4, ZPX, NOPR) OP(0xf4, ZPX, NOPR)
	OP(0x0c, ABS, NOPR)
	OP(0x1c, ABX, NOPR) OP(0x3c, ABX, NOPR) OP(0x5c, ABX, NOPR)
	OP(0x7c, ABX, NOPR) OP(0xdc, ABX, NOPR) OP(0xfc, ABX, NOPR)

	/* JAM: 02 12 22 32 42 52 62 72 92 B2 D2 F2 */
	default:
		c->pc--;
		c->jammed = 1;
		break;
	}

	c->cycles += cyc;
	return cyc;
}
