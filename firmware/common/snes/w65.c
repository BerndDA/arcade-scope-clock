/*
 * The 65816: one handler for each instruction and each width of A and of X, Y (w65ops.h, four times), each ending
 * in the jump to the next. N and Z are kept as the last result: Z when its lower 16 bits are 0, N in bit 15 or 16.
 */
#include "w65.h"

#ifdef PICO_BUILD
#include "pico.h"
#define FAST __not_in_flash("w65")
#define TABLE_AT __not_in_flash("w65_table")
#else
#define FAST
#define TABLE_AT
#endif
#define RARE(x) __builtin_expect(!!(x), 0)

typedef uint16_t __attribute__((aligned(1), may_alias)) u16;

/* anywhere, 24 bits; the way to the registers is taken seldom, so it is one call, the cycles through s->cyc */
static uint32_t __attribute__((noinline)) in8(struct w65 *s, uint32_t e) { return w65_in(s, e & 0xFFFFFF); }
static uint32_t __attribute__((noinline)) in16(struct w65 *s, uint32_t e) { const uint32_t l = w65_in(s, e & 0xFFFFFF); return l | w65_in(s, (e + 1) & 0xFFFFFF) << 8; }
static void __attribute__((noinline)) out8(struct w65 *s, uint32_t e, uint32_t v) { w65_out(s, e & 0xFFFFFF, v & 0xFF); }
static void __attribute__((noinline)) out16(struct w65 *s, uint32_t e, uint32_t v) { w65_out(s, e & 0xFFFFFF, v & 0xFF); w65_out(s, (e + 1) & 0xFFFFFF, v >> 8 & 0xFF); }
#define R8(e) ({ const uint32_t e_ = (e); uint32_t t_; const uintptr_t p_ = s->rd[e_ >> 13]; \
	if (RARE(!p_)) { s->cyc = cyc; t_ = in8(s, e_); cyc = s->cyc; } else t_ = *(uint8_t *)(p_ + e_); t_; })
#define R16(e) ({ const uint32_t e_ = (e); uint32_t t_; const uintptr_t p_ = s->rd[e_ >> 13]; \
	if (RARE(!p_)) { s->cyc = cyc; t_ = in16(s, e_); cyc = s->cyc; } else t_ = *(u16 *)(p_ + e_); t_; })
#define W8(e, v) do { const uint32_t e_ = (e), v_ = (v); const uintptr_t p_ = s->wr[e_ >> 13]; \
	if (RARE(!p_)) { s->cyc = cyc; out8(s, e_, v_); cyc = s->cyc; } else *(uint8_t *)(p_ + e_) = (uint8_t)v_; } while (0)
#define W16(e, v) do { const uint32_t e_ = (e), v_ = (v); const uintptr_t p_ = s->wr[e_ >> 13]; \
	if (RARE(!p_)) { s->cyc = cyc; out16(s, e_, v_); cyc = s->cyc; } else *(u16 *)(p_ + e_) = (uint16_t)v_; } while (0)
/* in the first 64 KB: nearly always the console's memory */
#define RZ8(e) ({ uint32_t z_ = (e); z_ < 0x2000 ? ram[z_] : R8(z_); })
#define RZ16(e) ({ uint32_t z_ = (e); z_ < 0x1FFF ? *(u16 *)(ram + z_) : R16(z_); })
#define WZ8(e, v) do { uint32_t z_ = (e), w_ = (v); if (z_ < 0x2000) ram[z_] = (uint8_t)w_; else W8(z_, w_); } while (0)
#define WZ16(e, v) do { uint32_t z_ = (e), w_ = (v); if (z_ < 0x1FFF) *(u16 *)(ram + z_) = (uint16_t)w_; else W16(z_, w_); } while (0)
/* the stack, always in the console's memory */
#define PUSH8(v) (ram[S & 0x1FFF] = (uint8_t)(v), S--)
#define PUSH16(v) (S -= 2, *(u16 *)(ram + ((S + 1) & 0x1FFF)) = (uint16_t)(v))
#define PULL8() (S++, ram[S & 0x1FFF])
#define PULL16() (S += 2, *(u16 *)(ram + ((S - 1) & 0x1FFF)))

#define PC ((uint32_t)((uintptr_t)ip - base))   /* with its bank */
#define JUMP(to) do { uint32_t j_ = (to); base = s->rd[j_ >> 13]; ip = (const uint8_t *)(base + j_); } while (0)

#define NZ8(v) (nz = (uint32_t)(v) << 8 & 0xFF00)
#define NZ16(v) (nz = (uint32_t)(v) & 0xFFFF)
#define IS_Z (!(nz & 0xFFFF))
#define IS_N (nz & 0x18000)

#define FLAGS() flags(s, c, nz, v)
#define FLAGS_(c, nz, v) (c | (IS_Z ? W65_Z : 0) | (IS_N ? W65_N : 0) | (v ? W65_V : 0) | (s->p & (W65_I | W65_X | W65_M)) | s->dec)
#define SETFLAGS(f) do { uint32_t g_ = (f); c = g_ & 1; v = g_ & W65_V; s->dec = g_ & W65_D; s->p = g_; \
	nz = (g_ & W65_Z ? 0 : 1) | (g_ & W65_N) << 9; if (g_ & W65_X) { X &= 0xFF; Y &= 0xFF; } tab = T[g_ >> 4 & 3]; } while (0)

/* The next one. W65_COUNT: a build that counts them, for the choice of the hot ones (test/count.c) */
#ifdef W65_COUNT
extern uint32_t w65_count[1024];
#define GO do { w65_count[(uint32_t)(tab - T[0]) + *ip]++; goto *tab[*ip++]; } while (0)
#else
#define GO goto *tab[*ip++]
#endif
#ifdef W65_STEP
#undef GO
#define GO goto out
#endif
/* after this many cycles the next one */
#define NEXT(n) do { cyc -= (n); if (RARE(cyc <= 0)) goto out; GO; } while (0)
/* an interrupt may be let in now */
#define NEXT_I(n) do { cyc -= (n); if (RARE(cyc <= 0 || (s->irq && !(s->p & W65_I)))) goto out; GO; } while (0)
/* fetches (fast ROM, as Super Mario Kart sets it; W65_FETCH=8: slow, as F-Zero), bytes of memory, cycles inside */
#ifndef W65_FETCH
#define W65_FETCH 6
#endif
#define T_(f, m, i) ((f) * W65_FETCH + (m) * 8 + (i) * 6)

static uint32_t FAST __attribute__((noinline)) flags(const struct w65 *s, uint32_t c, uint32_t nz, uint32_t v) { return FLAGS_(c, nz, v); }

/* Decimal, rare */
static uint32_t __attribute__((noinline)) dec_add(uint32_t a, uint32_t b, uint32_t c, int bytes, uint32_t *over)
{
	uint32_t r = 0, sum = c;
	const int digits = bytes * 2;
	for (int i = 0; i < digits; i++) {
		sum += (a >> 4 * i & 15) + (b >> 4 * i & 15);
		if (i == digits - 1) {   /* V from before the last digit's correction */
			const uint32_t t = r | (sum & 15) << 4 * i, sign = 8u << 4 * i;
			*over = ~(a ^ b) & (a ^ t) & sign;
		}
		if (sum > 9) sum += 6;
		r |= (sum & 15) << 4 * i;
		sum = sum > 15;
	}
	return r | sum << 16;
}
static uint32_t __attribute__((noinline)) dec_sub(uint32_t a, uint32_t b, uint32_t c, int bytes, uint32_t *over)
{
	uint32_t r = 0;
	int borrow = !c;
	const int digits = bytes * 2;
	for (int i = 0; i < digits; i++) {
		int d = (int)(a >> 4 * i & 15) - (int)(b >> 4 * i & 15) - borrow;
		if (i == digits - 1) {
			const uint32_t t = r | ((uint32_t)d & 15) << 4 * i, sign = 8u << 4 * i;
			*over = (a ^ b) & (a ^ t) & sign;
		}
		borrow = d < 0;
		if (d < 0) d -= 6;
		r |= ((uint32_t)d & 15) << 4 * i;
	}
	return r | (borrow ? 0 : 1u << 16);
}

#define ROW(m, h) &&m##h##0, &&m##h##1, &&m##h##2, &&m##h##3, &&m##h##4, &&m##h##5, &&m##h##6, &&m##h##7, \
	&&m##h##8, &&m##h##9, &&m##h##a, &&m##h##b, &&m##h##c, &&m##h##d, &&m##h##e, &&m##h##f
#define TABLE(m) { ROW(m, 0), ROW(m, 1), ROW(m, 2), ROW(m, 3), ROW(m, 4), ROW(m, 5), ROW(m, 6), ROW(m, 7), \
	ROW(m, 8), ROW(m, 9), ROW(m, a), ROW(m, b), ROW(m, c), ROW(m, d), ROW(m, e), ROW(m, f) }

#define GLUE_(m, h) m##h
#define GLUE(m, h) GLUE_(m, h)
#define OP(h) GLUE(MODE, h):

/*
 * On the Pico the handlers a game uses often are in the RAM (W65_HOT: w65hot.h, chosen by hot65.txt), and for the others
 * there is this file a second time, whole and in the flash (W65_STEP: w65_step, one instruction).
 */
#ifndef W65_HOT_H
#define W65_HOT_H "w65hot.h"   /* another game has its own */
#endif
#ifdef W65_HOT
void w65_step(struct w65 *s);
#endif
#ifdef W65_STEP
#undef FAST
#undef TABLE_AT
#define FAST
#define TABLE_AT
#define w65_run w65_step
void w65_step(struct w65 *s);
#endif
void FAST w65_run(struct w65 *s)
{
	static const void *const
	TABLE_AT
	T[4][256] =   /* [M X] */
#ifdef W65_HOT
#define W65_TABLE
#include W65_HOT_H
#undef W65_TABLE
	;
#else
	{ TABLE(ww_), TABLE(wb_), TABLE(bw_), TABLE(bb_) };
#endif
	uint8_t *const ram = s->ram;
	uint32_t A = s->a, X = s->x, Y = s->y, S = s->s, D = s->d, c, v, nz;
	int32_t cyc = s->cyc;
	const void *const *tab;
	const uint8_t *ip;
	uintptr_t base;
	SETFLAGS(s->p);
#ifndef W65_STEP
	if (s->nmi || (s->irq && !(s->p & W65_I))) {
		const uint32_t f = FLAGS();
		s->waiting = 0;
		if (!s->e) PUSH8(s->k >> 16);
		PUSH16(s->pc);
		PUSH8(f);
		const uint32_t from = s->nmi ? 0xFFEA : 0xFFEE;
		s->nmi = 0;
		s->p = (s->p & ~W65_D) | W65_I;
		s->dec = 0;
		s->k = 0;
		JUMP(R16(from));
		cyc -= T_(1, 6, 1);
	} else {
		if (s->waiting) {
			if (!s->irq) { s->cyc = 0; return; }
			s->waiting = 0;
		}
		JUMP(s->k | s->pc);
	}
	GO;
#else
	JUMP(s->k | s->pc);
	goto *tab[*ip++];
#endif

#ifdef W65_HOT
#include W65_HOT_H
cold:
	ip--;
	s->a = A & 0xFFFF; s->x = X; s->y = Y; s->s = S & 0xFFFF; s->d = D;
	s->p = FLAGS();
	s->pc = PC & 0xFFFF;
	s->cyc = cyc;
	w65_step(s);
	A = s->a; X = s->x; Y = s->y; S = s->s; D = s->d;
	cyc = s->cyc;
	SETFLAGS(s->p);
	JUMP(s->k | s->pc);
	NEXT_I(0);
#else
#define M8 0
#define X8 0
#define MODE ww_
#include "w65ops.h"
#undef X8
#undef MODE
#define X8 1
#define MODE wb_
#include "w65ops.h"
#undef M8
#undef X8
#undef MODE
#define M8 1
#define X8 0
#define MODE bw_
#include "w65ops.h"
#undef X8
#undef MODE
#define X8 1
#define MODE bb_
#include "w65ops.h"
#endif

out:
	s->a = A & 0xFFFF; s->x = X; s->y = Y; s->s = S & 0xFFFF; s->d = D;
	s->p = FLAGS();
	s->pc = PC & 0xFFFF;
	s->cyc = cyc;
}

#ifndef W65_STEP
void w65_reset(struct w65 *s)
{
	s->a = s->x = s->y = s->d = s->db = s->k = s->irq = s->nmi = s->waiting = 0;
	s->s = 0x1FF;
	s->e = 1;
	s->p = W65_I | W65_M | W65_X;
	s->pc = *(u16 *)(s->rd[0xFFFC >> 13] + 0xFFFC);
}
#endif
