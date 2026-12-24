/* The SPC700: made as the 65816 (w65.c); N and Z are kept as the last result, Z when its lower 8 bits are 0, N in bit 7 or 8 */
#include "spc.h"

#ifdef PICO_BUILD
#include "pico.h"
#define FAST __not_in_flash("spc")
#define TABLE_AT __not_in_flash("spc_table")
#else
#define FAST
#define TABLE_AT
#endif
#define RARE(x) __builtin_expect(!!(x), 0)

typedef uint16_t __attribute__((aligned(1), may_alias)) u16;

/* Which lines of 32 bytes were written, for a sound chip with a copy of its own (slink.h) */
#ifdef SPC_DIRTY
#ifdef SPC_STEP
extern uint32_t spc_dirty[64];
#else
uint32_t spc_dirty[64];
#endif
#define MARK(e) (spc_dirty[(e) >> 10] |= 1u << ((e) >> 5 & 31))
#else
#define MARK(e) (void)0
#endif

/* memory above the direct page's registers, or anywhere */
static void __attribute__((noinline)) out(struct spc *s, uint32_t e, uint32_t v)
{
	if (e - 0xF0 < 16) { spc_out(s, e, v & 0xFF); return; }
	MARK(e);
	if (s->rom) s->under[e - 0xFFC0] = (uint8_t)v;
	else s->ram[e] = (uint8_t)v;
}
#define R(e) ({ const uint32_t e_ = (e); uint32_t t_; if (RARE(e_ - 0xF0 < 16)) { s->cyc = cyc; t_ = spc_in(s, e_); } else t_ = ram[e_]; t_; })
#define W(e, v) do { const uint32_t e_ = (e), v_ = (v); if (RARE(e_ - 0xF0 < 16 || e_ >= 0xFFC0)) { s->cyc = cyc; out(s, e_, v_); } else { ram[e_] = (uint8_t)v_; MARK(e_); } } while (0)
#define PUSH(v) (ram[0x100 | SP] = (uint8_t)(v), SP = (SP - 1) & 0xFF)
#define PULL() (SP = (SP + 1) & 0xFF, ram[0x100 | SP])
#define PC ((uint32_t)(ip - ram))
#define JUMP(to) (ip = ram + ((to) & 0xFFFF))
#define W16AT(p) (*(const u16 *)(p))
#define NZ(v) (nz = (v) & 0xFF)
#define IS_Z (!(nz & 0xFF))
#define IS_N (nz & 0x180)
#define FLAGS() (c | (IS_Z ? PSW_Z : 0) | (IS_N ? PSW_N : 0) | (v ? PSW_V : 0) | (h ? PSW_H : 0) | dp >> 3 | s->ib)
#define SETFLAGS(f) do { const uint32_t g_ = (f); c = g_ & 1; v = g_ & PSW_V; h = g_ & PSW_H; dp = (g_ & PSW_P) << 3; \
	s->ib = g_ & (PSW_I | PSW_B); nz = (g_ & PSW_Z ? 0 : 1) | (g_ & PSW_N) << 1; } while (0)
#ifdef SPC_STEP   /* as w65.c: SPC_HOT the often used handlers in the RAM, SPC_STEP one instruction, from the flash */
#define GO goto out
#elif defined SPC_COUNT
extern uint32_t spc_count[256];
#define GO do { spc_count[*ip]++; goto *T[*ip++]; } while (0)
#else
#define GO goto *T[*ip++]
#endif
#define NEXT(n) do { cyc -= (n); if (RARE(cyc <= 0)) goto out; GO; } while (0)

#define ROW(h) &&o##h##0, &&o##h##1, &&o##h##2, &&o##h##3, &&o##h##4, &&o##h##5, &&o##h##6, &&o##h##7, \
	&&o##h##8, &&o##h##9, &&o##h##a, &&o##h##b, &&o##h##c, &&o##h##d, &&o##h##e, &&o##h##f

void spc_step(struct spc *s);
#ifdef SPC_STEP
#undef FAST
#undef TABLE_AT
#define FAST
#define TABLE_AT
#define spc_run spc_step
#endif
void FAST spc_run(struct spc *s)
{
	static const void *const
	TABLE_AT
	T[256] =
#ifndef SPC_HOT_H
#define SPC_HOT_H "spchot.h"   /* another game has its own */
#endif
#ifdef SPC_HOT
#define SPC_TABLE
#include SPC_HOT_H
#undef SPC_TABLE
	;
#else
	{ ROW(0), ROW(1), ROW(2), ROW(3), ROW(4), ROW(5), ROW(6), ROW(7), ROW(8), ROW(9), ROW(a), ROW(b), ROW(c), ROW(d), ROW(e), ROW(f) };
#endif
	uint8_t *const ram = s->ram;
	uint32_t A = s->a, X = s->x, Y = s->y, SP = s->sp, c, v, h, nz, dp;
	int32_t cyc = s->cyc;
	const uint8_t *ip = ram + s->pc;
	SETFLAGS(s->p);
#ifdef SPC_STEP
	goto *T[*ip++];
#else
	GO;
#endif
#ifdef SPC_HOT
#include SPC_HOT_H
cold:
	ip--;
	s->a = A; s->x = X; s->y = Y; s->sp = SP;
	s->p = FLAGS();
	s->pc = PC & 0xFFFF;
	s->cyc = cyc;
	spc_step(s);
	A = s->a; X = s->x; Y = s->y; SP = s->sp;
	cyc = s->cyc;
	ip = ram + s->pc;
	SETFLAGS(s->p);
	NEXT(0);
#else
#include "spcops.h"
#endif
out:
	s->a = A; s->x = X; s->y = Y; s->sp = SP;
	s->p = FLAGS();
	s->pc = PC & 0xFFFF;
	s->cyc = cyc;
}
