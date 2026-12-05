/*
 * NMOS 6502 interpreter. Decodes by the opcode's aaabbbcc bit groups, with the
 * irregular opcodes handled one by one. Read-modify-write instructions write
 * only the final value (no dummy write), which is fine for music players.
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

#define RD(a)    c64_read(a)
#define WR(a, v) c64_write((a), (v))

static inline uint8_t fetch(struct cpu6502 *c)
{
	return RD(c->pc++);
}

static inline uint16_t fetch16(struct cpu6502 *c)
{
	uint16_t lo = fetch(c);

	return lo | ((uint16_t)fetch(c) << 8);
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

/* ------------------------------------------------------- addressing */

enum mode {
	M_IZX, M_ZP, M_IMM, M_ABS, M_IZY, M_ZPX, M_ABY, M_ABX, M_ZPY, M_IMP,
};

/* Group 01 and 11 modes by bbb */
static const uint8_t mode01[8] = {M_IZX, M_ZP, M_IMM, M_ABS, M_IZY, M_ZPX, M_ABY, M_ABX};

static uint16_t ea(struct cpu6502 *c, enum mode m, int *extra, bool penalty)
{
	uint16_t base, addr;
	uint8_t zp;

	switch (m) {
	case M_IMM:
		return c->pc++;
	case M_ZP:
		return fetch(c);
	case M_ZPX:
		return (uint8_t)(fetch(c) + c->x);
	case M_ZPY:
		return (uint8_t)(fetch(c) + c->y);
	case M_ABS:
		return fetch16(c);
	case M_ABX:
		base = fetch16(c);
		addr = base + c->x;
		break;
	case M_ABY:
		base = fetch16(c);
		addr = base + c->y;
		break;
	case M_IZX:
		zp = fetch(c) + c->x;
		return RD(zp) | (RD((uint8_t)(zp + 1)) << 8);
	case M_IZY:
		zp = fetch(c);
		base = RD(zp) | (RD((uint8_t)(zp + 1)) << 8);
		addr = base + c->y;
		break;
	default:
		return 0;
	}
	if (penalty && ((base ^ addr) & 0xff00)) {
		(*extra)++;
	}
	return addr;
}

static void branch(struct cpu6502 *c, bool take, int *extra)
{
	int8_t off = (int8_t)fetch(c);

	if (take) {
		uint16_t dst = c->pc + off;

		*extra += ((dst ^ c->pc) & 0xff00) ? 2 : 1;
		c->pc = dst;
	}
}

/* ---------------------------------------------------------- execute */

int cpu_step(struct cpu6502 *c)
{
	uint8_t op = fetch(c);
	uint8_t aaa = op >> 5, bbb = (op >> 2) & 7, cc = op & 3;
	int extra = 0;
	uint16_t addr;
	uint8_t v;

	/* Irregular opcodes first */
	switch (op) {
	case 0x00: /* BRK */
		c->pc++;
		cpu_push(c, c->pc >> 8);
		cpu_push(c, c->pc & 0xff);
		cpu_push(c, c->p | FLAG_B | FLAG_U);
		c->p |= FLAG_I;
		c->pc = RD(0xfffe) | (RD(0xffff) << 8);
		goto done;
	case 0x20: /* JSR */
		addr = fetch16(c);
		c->pc--;
		cpu_push(c, c->pc >> 8);
		cpu_push(c, c->pc & 0xff);
		c->pc = addr;
		goto done;
	case 0x40: /* RTI */
		c->p = (pull(c) & ~FLAG_B) | FLAG_U;
		c->pc = pull(c);
		c->pc |= pull(c) << 8;
		goto done;
	case 0x60: /* RTS */
		c->pc = pull(c);
		c->pc |= pull(c) << 8;
		c->pc++;
		goto done;
	case 0x4c: /* JMP abs */
		c->pc = fetch16(c);
		goto done;
	case 0x6c: /* JMP (ind), with the page-wrap bug */
		addr = fetch16(c);
		c->pc = RD(addr) | (RD((addr & 0xff00) | ((addr + 1) & 0xff)) << 8);
		goto done;
	case 0x08: cpu_push(c, c->p | FLAG_B | FLAG_U); goto done;            /* PHP */
	case 0x28: c->p = (pull(c) & ~FLAG_B) | FLAG_U; goto done;           /* PLP */
	case 0x48: cpu_push(c, c->a); goto done;                             /* PHA */
	case 0x68: c->a = pull(c); setnz(c, c->a); goto done;                /* PLA */
	case 0x88: c->y--; setnz(c, c->y); goto done;                        /* DEY */
	case 0xa8: c->y = c->a; setnz(c, c->y); goto done;                   /* TAY */
	case 0xc8: c->y++; setnz(c, c->y); goto done;                        /* INY */
	case 0xe8: c->x++; setnz(c, c->x); goto done;                        /* INX */
	case 0x18: c->p &= ~FLAG_C; goto done;                               /* CLC */
	case 0x38: c->p |= FLAG_C; goto done;                                /* SEC */
	case 0x58: c->p &= ~FLAG_I; goto done;                               /* CLI */
	case 0x78: c->p |= FLAG_I; goto done;                                /* SEI */
	case 0x98: c->a = c->y; setnz(c, c->a); goto done;                   /* TYA */
	case 0xb8: c->p &= ~FLAG_V; goto done;                               /* CLV */
	case 0xd8: c->p &= ~FLAG_D; goto done;                               /* CLD */
	case 0xf8: c->p |= FLAG_D; goto done;                                /* SED */
	case 0x8a: c->a = c->x; setnz(c, c->a); goto done;                   /* TXA */
	case 0xaa: c->x = c->a; setnz(c, c->x); goto done;                   /* TAX */
	case 0xca: c->x--; setnz(c, c->x); goto done;                        /* DEX */
	case 0x9a: c->sp = c->x; goto done;                                  /* TXS */
	case 0xba: c->x = c->sp; setnz(c, c->x); goto done;                  /* TSX */
	case 0xea: case 0x1a: case 0x3a: case 0x5a: case 0x7a: case 0xda: case 0xfa:
		goto done;                                                   /* NOP */
	case 0x0a: c->a = asl(c, c->a); goto done;
	case 0x2a: c->a = rol(c, c->a); goto done;
	case 0x4a: c->a = lsr(c, c->a); goto done;
	case 0x6a: c->a = ror(c, c->a); goto done;
	case 0x10: branch(c, !(c->p & FLAG_N), &extra); goto done;
	case 0x30: branch(c, c->p & FLAG_N, &extra); goto done;
	case 0x50: branch(c, !(c->p & FLAG_V), &extra); goto done;
	case 0x70: branch(c, c->p & FLAG_V, &extra); goto done;
	case 0x90: branch(c, !(c->p & FLAG_C), &extra); goto done;
	case 0xb0: branch(c, c->p & FLAG_C, &extra); goto done;
	case 0xd0: branch(c, !(c->p & FLAG_Z), &extra); goto done;
	case 0xf0: branch(c, c->p & FLAG_Z, &extra); goto done;

	/* JAM */
	case 0x02: case 0x12: case 0x22: case 0x32: case 0x42: case 0x52:
	case 0x62: case 0x72: case 0x92: case 0xb2: case 0xd2: case 0xf2:
		c->pc--;
		c->jammed = 1;
		goto done;

	/* Undocumented immediates */
	case 0x0b: case 0x2b: /* ANC */
		c->a &= fetch(c);
		setnz(c, c->a);
		setc(c, c->a & 0x80);
		goto done;
	case 0x4b: /* ALR */
		c->a = lsr(c, c->a & fetch(c));
		goto done;
	case 0x6b: /* ARR */
		c->a &= fetch(c);
		c->a = (c->a >> 1) | ((c->p & FLAG_C) << 7);
		setnz(c, c->a);
		setc(c, c->a & 0x40);
		c->p = (((c->a >> 6) ^ (c->a >> 5)) & 1) ? (c->p | FLAG_V) : (c->p & ~FLAG_V);
		goto done;
	case 0x8b: /* XAA (unstable) */
		c->a = (c->a | 0xee) & c->x & fetch(c);
		setnz(c, c->a);
		goto done;
	case 0xab: /* LXA (unstable) */
		c->a = c->x = (c->a | 0xee) & fetch(c);
		setnz(c, c->a);
		goto done;
	case 0xcb: { /* SBX */
		uint8_t ax = c->a & c->x, m = fetch(c);

		setc(c, ax >= m);
		c->x = ax - m;
		setnz(c, c->x);
		goto done;
	}
	case 0xeb: /* SBC # (undocumented copy) */
		sbc(c, fetch(c));
		goto done;
	case 0x80: case 0x82: case 0x89: case 0xc2: case 0xe2: /* NOP # */
		c->pc++;
		goto done;

	/* Undocumented stores with the H+1 quirk */
	case 0x93: /* SHA (zp),y */
		addr = ea(c, M_IZY, &extra, false);
		WR(addr, c->a & c->x & ((addr >> 8) + 1));
		goto done;
	case 0x9f: /* SHA abs,y */
		addr = ea(c, M_ABY, &extra, false);
		WR(addr, c->a & c->x & ((addr >> 8) + 1));
		goto done;
	case 0x9e: /* SHX abs,y */
		addr = ea(c, M_ABY, &extra, false);
		WR(addr, c->x & ((addr >> 8) + 1));
		goto done;
	case 0x9c: /* SHY abs,x */
		addr = ea(c, M_ABX, &extra, false);
		WR(addr, c->y & ((addr >> 8) + 1));
		goto done;
	case 0x9b: /* TAS abs,y */
		addr = ea(c, M_ABY, &extra, false);
		c->sp = c->a & c->x;
		WR(addr, c->sp & ((addr >> 8) + 1));
		goto done;
	case 0xbb: /* LAS abs,y */
		addr = ea(c, M_ABY, &extra, true);
		c->a = c->x = c->sp = RD(addr) & c->sp;
		setnz(c, c->a);
		goto done;
	default:
		break;
	}

	if (cc == 0) {
		/* Remaining cc=00: BIT, STY, LDY, CPY, CPX and the NOPs */
		static const uint8_t mode00[8] = {M_IMM, M_ZP, M_IMP, M_ABS, M_IMP, M_ZPX, M_IMP, M_ABX};
		enum mode m = mode00[bbb];

		addr = ea(c, m, &extra, aaa != 4);
		switch (aaa) {
		case 1: /* BIT */
			v = RD(addr);
			c->p = (c->p & ~(FLAG_N | FLAG_V | FLAG_Z)) | (v & (FLAG_N | FLAG_V)) |
			       ((c->a & v) ? 0 : FLAG_Z);
			break;
		case 4: WR(addr, c->y); break;                       /* STY */
		case 5: c->y = RD(addr); setnz(c, c->y); break;      /* LDY */
		case 6: cmp(c, c->y, RD(addr)); break;               /* CPY */
		case 7: cmp(c, c->x, RD(addr)); break;               /* CPX */
		default: (void)RD(addr); break;                      /* NOP zp/abs/zp,x/abs,x */
		}
		goto done;
	}

	if (cc == 1) {
		enum mode m = mode01[bbb];

		addr = ea(c, m, &extra, aaa != 4);
		switch (aaa) {
		case 0: c->a |= RD(addr); setnz(c, c->a); break;     /* ORA */
		case 1: c->a &= RD(addr); setnz(c, c->a); break;     /* AND */
		case 2: c->a ^= RD(addr); setnz(c, c->a); break;     /* EOR */
		case 3: adc(c, RD(addr)); break;                     /* ADC */
		case 4: WR(addr, c->a); break;                       /* STA */
		case 5: c->a = RD(addr); setnz(c, c->a); break;      /* LDA */
		case 6: cmp(c, c->a, RD(addr)); break;               /* CMP */
		case 7: sbc(c, RD(addr)); break;                     /* SBC */
		}
		goto done;
	}

	if (cc == 2) {
		/* bbb: 0 imm (LDX), 1 zp, 3 abs, 5 zp,x, 7 abs,x; STX/LDX index with y */
		enum mode m;

		switch (bbb) {
		case 0: m = M_IMM; break;
		case 1: m = M_ZP; break;
		case 3: m = M_ABS; break;
		case 5: m = (aaa == 4 || aaa == 5) ? M_ZPY : M_ZPX; break;
		case 7: m = (aaa == 5) ? M_ABY : M_ABX; break;
		default: goto done; /* not reached: handled above */
		}
		addr = ea(c, m, &extra, aaa == 5);
		switch (aaa) {
		case 0: WR(addr, asl(c, RD(addr))); break;
		case 1: WR(addr, rol(c, RD(addr))); break;
		case 2: WR(addr, lsr(c, RD(addr))); break;
		case 3: WR(addr, ror(c, RD(addr))); break;
		case 4: WR(addr, c->x); break;                       /* STX */
		case 5: c->x = RD(addr); setnz(c, c->x); break;      /* LDX */
		case 6: v = RD(addr) - 1; WR(addr, v); setnz(c, v); break; /* DEC */
		case 7: v = RD(addr) + 1; WR(addr, v); setnz(c, v); break; /* INC */
		}
		goto done;
	}

	/* cc == 3: undocumented combinations of groups 01 and 10 */
	{
		enum mode m = mode01[bbb];

		if (aaa == 4 || aaa == 5) {
			if (m == M_ZPX) {
				m = M_ZPY;
			} else if (m == M_ABX) {
				m = M_ABY;
			}
		}
		addr = ea(c, m, &extra, aaa == 5);
		switch (aaa) {
		case 0: v = asl(c, RD(addr)); WR(addr, v); c->a |= v; setnz(c, c->a); break; /* SLO */
		case 1: v = rol(c, RD(addr)); WR(addr, v); c->a &= v; setnz(c, c->a); break; /* RLA */
		case 2: v = lsr(c, RD(addr)); WR(addr, v); c->a ^= v; setnz(c, c->a); break; /* SRE */
		case 3: v = ror(c, RD(addr)); WR(addr, v); adc(c, v); break;                 /* RRA */
		case 4: WR(addr, c->a & c->x); break;                                        /* SAX */
		case 5: c->a = c->x = RD(addr); setnz(c, c->a); break;                       /* LAX */
		case 6: v = RD(addr) - 1; WR(addr, v); cmp(c, c->a, v); break;               /* DCP */
		case 7: v = RD(addr) + 1; WR(addr, v); sbc(c, v); break;                     /* ISC */
		}
	}

done:
	extra += base_cycles[op];
	c->cycles += extra;
	return extra;
}
