/*
 * The acts' Lua, see script.h. Each act gets a fresh Lua in its fixed memory: what one leaves behind, or breaks, is
 * gone with it. There is no standard library: only the functions below, and none reaches further than the clock's
 * parts, the picture and the math. An act that takes too long, wants too much memory or makes a mistake ends there.
 */
#include "script.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "figures.h"
#include "parts.h"
#include "../lua/lua.h"

#ifndef CRAZY_MEMORY
#define CRAZY_MEMORY (48 * 1024)
#endif
#define STEPS_FRAME 20000       /* steps of the virtual machine in one update or draw, */
#define STEPS_START 60000
#define STEPS_CHECK 50          /* looked at after so many */
#define SHAPES_FRAME 400        /* what one draw may put on the picture, */
#define ORBITS_FRAME 500        /* and with the clock itself: beyond 625 the picture flickers */
#define LONGEST 45.0f           /* seconds: an act that doesn't end ends here */
#define FAR 1.6f                /* nothing is seen of what is further out */

/* ---- its memory: blocks in a row, each with its size in front, the lowest bit set: in use. First fit */
struct block { uint32_t size; };        /* with this head, a multiple of 8 */
#define HEAD 8u                         /* what is behind it stays on multiples of 8 */
static uint8_t memory[CRAZY_MEMORY] __attribute__((aligned(8)));
static uint32_t in_use, most_used, first_free;
static struct block *at(uint32_t o) { return (struct block *)(void *)(memory + o); }

static void memory_fresh(void)
{
	at(0)->size = CRAZY_MEMORY;
	in_use = first_free = 0;
}
/* The free ones behind it become part of it */
static uint32_t joined(uint32_t o)
{
	uint32_t size = at(o)->size & ~1u;
	while (o + size < CRAZY_MEMORY && !(at(o + size)->size & 1)) size += at(o + size)->size;
	return size;
}
static void set_block(uint32_t o, uint32_t need, uint32_t size)
{
	if (size - need >= 16) at(o + need)->size = size - need;
	else need = size;
	at(o)->size = need | 1;
	in_use += need;
	if (in_use > most_used) most_used = in_use;
}
static void *take(size_t n)
{
	const uint32_t need = ((uint32_t)n + HEAD + 7) & ~7u;
	bool first = true;
	for (uint32_t o = first_free; o < CRAZY_MEMORY; o += at(o)->size & ~1u) {
		if (at(o)->size & 1) continue;
		at(o)->size = joined(o);
		if (first) first_free = o;
		first = false;
		if (at(o)->size < need) continue;
		set_block(o, need, at(o)->size);
		return memory + o + HEAD;
	}
	return NULL;
}
static void give_back(void *p)
{
	const uint32_t o = (uint32_t)((uint8_t *)p - memory) - HEAD;
	in_use -= at(o)->size & ~1u;
	at(o)->size &= ~1u;
	if (o < first_free) first_free = o;
}
static void *allocate(void *ud, void *p, size_t was, size_t n)
{
	(void)ud;
	if (!n) {
		if (p) give_back(p);
		return NULL;
	}
	if (n > CRAZY_MEMORY) return NULL;
	if (!p) return take(n);
	const uint32_t o = (uint32_t)((uint8_t *)p - memory) - HEAD, need = ((uint32_t)n + HEAD + 7) & ~7u, has = at(o)->size & ~1u;
	if (need <= has || joined(o) >= need) {   /* smaller, or there is room behind it */
		const uint32_t size = joined(o);
		in_use -= has;
		if (first_free > o) first_free = o;     /* it may have been in there */
		set_block(o, need, size);
		return p;
	}
	void *q = take(n);
	if (!q) return NULL;
	memcpy(q, p, was < n ? was : n);
	give_back(p);
	return q;
}

/* ---- the act */
static lua_State *lua;
static char act[32], error[120];
static float age;                       /* seconds */
static bool finished, drawing;
static int steps, limit, most_steps, shapes;
static struct scope_dl *picture;

const char *script_name(void) { return act; }
const char *script_error(void) { return error; }
void script_cost(int *s, int *bytes) { *s = most_steps; *bytes = (int)most_used; }

static int oops(lua_State *L, const char *what)
{
	lua_Debug d;
	int line = 0;
	for (int i = 0; lua_getstack(L, i, &d); i++) if (lua_getinfo(L, "l", &d) && d.currentline > 0) { line = d.currentline; break; }
	lua_pushfstring(L, "%d: %s", line, what);
	return lua_error(L);
}
static void look(lua_State *L, lua_Debug *d)
{
	(void)d;
	steps += STEPS_CHECK;
	if (steps > limit) oops(L, "too many steps: a loop that doesn't end?");
}

/* The arguments: a number that is missing or none is a mistake, never a strange picture */
static const char *function(lua_State *L)
{
	lua_Debug d;
	return lua_getstack(L, 0, &d) && lua_getinfo(L, "n", &d) && d.name ? d.name : "a function";
}
static float n_(lua_State *L, int i)
{
	int ok;
	const float x = lua_tonumberx(L, i, &ok);
	if (ok && isfinite(x)) return fminf(fmaxf(x, -1e6f), 1e6f);
	char s[80];
	snprintf(s, sizeof s, "%s: argument %d is %s", function(L), i, ok ? "not finite" : lua_isnoneornil(L, i) ? "missing" : "not a number");
	oops(L, s);
	return 0.0f;
}
static float opt(lua_State *L, int i, float x) { return lua_isnoneornil(L, i) ? x : n_(L, i); }
static bool yes(lua_State *L, int i, bool x) { return lua_isnoneornil(L, i) ? x : lua_isnumber(L, i) ? n_(L, i) != 0.0f : lua_toboolean(L, i); }
static int whole(lua_State *L, int i, int from, int to)
{
	const float x = floorf(n_(L, i));
	if (x >= (float)from && x <= (float)to) return (int)x;
	char s[80];
	snprintf(s, sizeof s, "%s: argument %d is %d, not %d to %d", function(L), i, (int)x, from, to);
	return oops(L, s);
}
static int hand(lua_State *L) { return whole(L, 1, 1, 3) - 1; }
static int numeral(lua_State *L) { return whole(L, 1, 0, 12) % 12; }
static int give(lua_State *L, float x) { lua_pushnumber(L, x); return 1; }
static int give2(lua_State *L, float x, float y) { lua_pushnumber(L, x); lua_pushnumber(L, y); return 2; }
#define F(name) static int f_##name(lua_State *L)

/* ---- math */
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
F(sin) { return give(L, sinf(n_(L, 1))); }
F(cos) { return give(L, cosf(n_(L, 1))); }
F(atan) { return give(L, atan2f(n_(L, 1), opt(L, 2, 1.0f))); }
F(sqrt) { return give(L, sqrtf(fmaxf(0.0f, n_(L, 1)))); }
F(abs) { return give(L, fabsf(n_(L, 1))); }
F(exp) { return give(L, expf(fminf(n_(L, 1), 13.0f))); }
F(floor) { lua_pushinteger(L, (lua_Integer)floorf(n_(L, 1))); return 1; }
F(ceil) { lua_pushinteger(L, (lua_Integer)ceilf(n_(L, 1))); return 1; }
F(min) { float x = n_(L, 1); for (int i = 2; i <= lua_gettop(L); i++) x = fminf(x, n_(L, i)); return give(L, x); }
F(max) { float x = n_(L, 1); for (int i = 2; i <= lua_gettop(L); i++) x = fmaxf(x, n_(L, i)); return give(L, x); }
F(clamp) { return give(L, clampf(n_(L, 1), n_(L, 2), n_(L, 3))); }
F(mix) { const float a = n_(L, 1); return give(L, a + (n_(L, 2) - a) * n_(L, 3)); }
F(smooth) { const float x = clampf(n_(L, 1), 0.0f, 1.0f); return give(L, x * x * (3.0f - 2.0f * x)); }
F(wrap) { const float a = n_(L, 1); return give(L, a - SCOPE_TAU * floorf(a / SCOPE_TAU + 0.5f)); }
F(random) { const float a = n_(L, 1), b = n_(L, 2); return give(L, a + (b - a) * scope_randf()); }
F(pick) { const int n = whole(L, 1, 1, 10000); lua_pushinteger(L, (lua_Integer)(scope_rand() % (unsigned)n) + 1); return 1; }
/* The ground of those who come over the top: the dial, to its sides a slope down to the picture's edge */
#define EDGE 0.60f
F(ground)
{
	const float x = n_(L, 1), a = fabsf(x);
	return give(L, a < EDGE ? sqrtf(CZ_R * CZ_R - x * x) : sqrtf(CZ_R * CZ_R - EDGE * EDGE) - (a - EDGE) * 0.75f);
}
F(hop)
{
	const float period = n_(L, 2), t = n_(L, 1) / (period > 0.01f ? period : 0.01f), k = t - floorf(t);
	return give(L, 4.0f * n_(L, 3) * k * (1.0f - k));
}
F(bounce)
{
	float x = n_(L, 1), y = n_(L, 2), vx = n_(L, 3), vy = n_(L, 4);
	const bool hit = cz_bounce(&x, &y, &vx, &vy, n_(L, 5), opt(L, 6, 1.0f));
	give2(L, x, y);
	give2(L, vx, vy);
	lua_pushboolean(L, hit);
	return 5;
}

/* ---- tables */
F(next)
{
	lua_settop(L, 2);
	if (lua_next(L, 1)) return 2;
	lua_pushnil(L);
	return 1;
}
static void table(lua_State *L) { if (!lua_istable(L, 1)) oops(L, "a table was expected"); }
F(pairs) { table(L); lua_pushcfunction(L, f_next); lua_pushvalue(L, 1); lua_pushnil(L); return 3; }
F(inext)
{
	const lua_Integer i = lua_tointeger(L, 2) + 1;
	lua_pushinteger(L, i);
	return lua_geti(L, 1, i) == LUA_TNIL ? 1 : 2;
}
F(ipairs) { table(L); lua_pushcfunction(L, f_inext); lua_pushvalue(L, 1); lua_pushinteger(L, 0); return 3; }
F(insert)
{
	table(L);
	const lua_Integer n = (lua_Integer)lua_rawlen(L, 1);
	if (lua_gettop(L) < 3) { lua_settop(L, 2); lua_rawseti(L, 1, n + 1); return 0; }
	const int to = whole(L, 2, 1, (int)n + 1);
	for (lua_Integer i = n; i >= to; i--) { lua_rawgeti(L, 1, i); lua_rawseti(L, 1, i + 1); }
	lua_settop(L, 3);
	lua_rawseti(L, 1, to);
	return 0;
}
F(remove)
{
	table(L);
	const int n = (int)lua_rawlen(L, 1);
	if (!n) return 0;
	const int from = lua_isnoneornil(L, 2) ? n : whole(L, 2, 1, n);
	lua_rawgeti(L, 1, from);
	for (int i = from; i < n; i++) { lua_rawgeti(L, 1, i + 1); lua_rawseti(L, 1, i); }
	lua_pushnil(L);
	lua_rawseti(L, 1, n);
	return 1;
}

/* ---- the clock's parts: in update and at the start; draw only looks */
static void acts(lua_State *L)
{
	if (!drawing) return;
	char s[60];
	snprintf(s, sizeof s, "%s: only in update, not in draw", function(L));
	oops(L, s);
}
F(angle) { return give(L, cz_angle(hand(L))); }
F(true_angle) { return give(L, cz_true(hand(L))); }
F(length) { return give(L, cz_length(hand(L))); }
F(tip)
{
	const int h = hand(L);
	const float a = cz_angle(h), r = cz_length(h) * opt(L, 2, 1.0f);
	return give2(L, sinf(a) * r, cosf(a) * r);
}
F(push) { acts(L); cz_push(hand(L), n_(L, 2)); return 0; }
F(set) { acts(L); cz_set(hand(L), n_(L, 2)); return 0; }
F(release) { acts(L); cz_release(hand(L), opt(L, 2, 0.0f)); return 0; }
F(stretch) { acts(L); cz_stretch(hand(L), n_(L, 2)); return 0; }
F(home) { float x, y; cz_home(numeral(L), &x, &y); return give2(L, x, y); }
F(numeral)
{
	static const char *const how[] = {"home", "loose", "held"};
	float x, y;
	const int s = cz_num(numeral(L), &x, &y);
	give2(L, x, y);
	lua_pushstring(L, how[s]);
	return 3;
}
F(loosen) { acts(L); cz_loosen(numeral(L), opt(L, 2, 0.0f), opt(L, 3, 0.0f)); return 0; }
F(carry) { acts(L); cz_carry(numeral(L), clampf(n_(L, 2), -2.0f, 2.0f), clampf(n_(L, 3), -2.0f, 2.0f)); return 0; }
F(knock) { acts(L); lua_pushinteger(L, cz_knock(n_(L, 1), n_(L, 2), n_(L, 3), opt(L, 4, 0.0f), opt(L, 5, 0.0f))); return 1; }
F(shake) { acts(L); cz_shake(n_(L, 1), n_(L, 2)); return 0; }
F(lean) { acts(L); cz_lean(n_(L, 1), n_(L, 2)); return 0; }
F(shaken) { float x, y; (void)L; cz_shaken(&x, &y); return give2(L, x, y); }
static int effect(lua_State *L, int kind)
{
	acts(L);
	const float x = n_(L, 1), y = n_(L, 2);
	if (fabsf(x) < 1.2f && fabsf(y) < 1.2f) cz_effect(kind, x, y, clampf(opt(L, 3, 0.06f), 0.01f, 0.3f), clampf(opt(L, 4, 0.5f), 0.05f, 3.0f));
	return 0;
}
F(burst) { return effect(L, CZ_BURST); }
F(ring) { return effect(L, CZ_RING); }
F(sound)
{
	acts(L);
	const char *s = lua_type(L, 1) == LUA_TSTRING ? lua_tostring(L, 1) : "";
	for (int e = 0; e < SCOPE_SFX_COUNT; e++) if (e != SCOPE_SFX_TRAILER && !strcmp(s, scope_sfx_name(e))) { cz_sound(e); return 0; }
	return oops(L, "sound: no such sound");
}
F(orb)
{
	float x, y;
	return cz_orb(whole(L, 1, 1, CZ_ORBS) - 1, &x, &y) ? give2(L, x, y) : 0;
}
F(new_orb) { acts(L); lua_pushboolean(L, cz_orb_new(clampf(n_(L, 1), -1.5f, 1.5f), clampf(n_(L, 2), -1.5f, 1.5f), opt(L, 3, 0.0f), opt(L, 4, 0.0f))); return 1; }
F(take_orb) { acts(L); cz_orb_gone(whole(L, 1, 1, CZ_ORBS) - 1); return 0; }
F(finish) { acts(L); finished = true; return 0; }

/* ---- the picture: x, y around the dial's middle, as all else */
static void another(lua_State *L)
{
	if (++shapes > SHAPES_FRAME || (!(shapes & 7) && scope_dl_orbits(picture) > ORBITS_FRAME)) oops(L, "too much on the picture");
}
static bool seen(lua_State *L, float *x, float *y)
{
	if (!drawing) oops(L, "drawing: only in draw");
	*x = n_(L, 1);
	*y = n_(L, 2) + CZ_CY;
	another(L);
	return fabsf(*x) < FAR && fabsf(*y) < FAR;
}
static float size_(lua_State *L, int i) { return clampf(opt(L, i, 1.0f), 0.05f, 6.0f); }
F(line)
{
	float x, y;
	const float x2 = n_(L, 3), y2 = n_(L, 4) + CZ_CY;
	if (seen(L, &x, &y) && fabsf(x2) < FAR && fabsf(y2) < FAR) scope_line(picture, x, y, x2, y2);
	return 0;
}
F(circle)
{
	float x, y;
	const float r = n_(L, 3);
	if (seen(L, &x, &y) && r > 0.0f && r < FAR) scope_circle(picture, x, y, r, 0xFF);
	return 0;
}
F(ellipse)
{
	float x, y;
	const float rx = n_(L, 3), ry = n_(L, 4);
	const int lit = lua_isnoneornil(L, 5) ? 0xFF : whole(L, 5, 0, 255);
	if (seen(L, &x, &y) && rx >= 0.0f && ry >= 0.0f && rx < FAR && ry < FAR && lit) scope_ellipse(picture, x, y, rx, ry, (uint8_t)lit);
	return 0;
}
/* lines({x1, y1, x2, y2, ...}, x, y, size, turn, flip): a drawing of one's own */
F(lines)
{
	table(L);
	lua_pushvalue(L, 1);
	lua_remove(L, 1);                 /* the table behind the others, the numbers as in the others */
	const int t = lua_gettop(L), n = (int)lua_rawlen(L, t);
	lua_pushnil(L);                   /* so that the options before it are nil, not the table */
	const float size = t > 3 ? n_(L, 3) : 1.0f, turn = t > 4 ? opt(L, 4, 0.0f) : 0.0f, f = t > 5 && yes(L, 5, false) ? -size : size;
	const float c = cosf(turn), s = sinf(turn);
	float x, y, lx = 0.0f, ly = 0.0f;
	const bool on = seen(L, &x, &y);
	for (int i = 1; i + 1 <= n; i += 2) {
		lua_rawgeti(L, t, i);
		lua_rawgeti(L, t, i + 1);
		const float a = n_(L, -2) * f, b = n_(L, -1) * size, px = x + a * c - b * s, py = y + a * s + b * c;
		lua_settop(L, t + 1);
		if (i > 1) {
			another(L);
			if (on && fabsf(px) < FAR && fabsf(py) < FAR && fabsf(lx) < FAR && fabsf(ly) < FAR) scope_line(picture, lx, ly, px, py);
		}
		lx = px;
		ly = py;
	}
	return 0;
}
/* The figures: size 1 is how big they usually are here; right: they look to the right */
F(giana) { float x, y; if (seen(L, &x, &y)) scope_giana(picture, x, y, 0.0100f * size_(L, 3), yes(L, 4, true), opt(L, 5, 0.0f), opt(L, 6, 0.0f), opt(L, 7, 0.0f), clampf(opt(L, 8, 0.0f), 0.0f, 1.5f)); return 0; }
F(mario)
{
	/* smwhero.c's poses */
	static const struct { const char *name; uint8_t pose; } poses[] = {{"stand", 0x00}, {"walk1", 0x00}, {"walk2", 0x01}, {"walk3", 0x02}, {"run1", 0x04}, {"run2", 0x05}, {"run3", 0x06}, {"jump", 0x0B}, {"leap", 0x0C}, {"fall", 0x24}, {"brake", 0x0D}, {"kick", 0x0E}, {"duck", 0x3C}, {"front", 0x0F}, {"back", 0x45}, {"dead", 0x3E}};
	float x, y;
	int pose = 0;
	if (lua_type(L, 5) == LUA_TSTRING) {
		const char *s = lua_tostring(L, 5);
		size_t i = 0;
		while (i < sizeof poses / sizeof poses[0] && strcmp(s, poses[i].name)) i++;
		if (i == sizeof poses / sizeof poses[0]) return oops(L, "mario: no such pose");
		pose = poses[i].pose;
	}
	if (seen(L, &x, &y)) fig_hero(picture, x, y, 0.0085f * size_(L, 3), yes(L, 4, true), pose);
	return 0;
}
F(dragon) { float x, y; if (seen(L, &x, &y)) fig_ember(picture, x, y, 0.0112f * size_(L, 3), yes(L, 4, true), yes(L, 6, false), fabsf(opt(L, 5, 0.0f))); return 0; }
F(kart) { float x, y; if (seen(L, &x, &y)) fig_kart(picture, x, y, 0.0043f * size_(L, 3), yes(L, 4, true), lua_isnoneornil(L, 5) ? 0 : whole(L, 5, 1, 8) - 1, opt(L, 6, 0.0f)); return 0; }
static const char *const items[] = {"mushroom", "feather", "star", "banana", "green shell", "red shell", "ghost", "coin", "lightning"};
F(item)
{
	float x, y;
	const char *s = lua_type(L, 5) == LUA_TSTRING ? lua_tostring(L, 5) : "";
	for (int i = 0; i < (int)(sizeof items / sizeof items[0]); i++) {
		if (strcmp(s, items[i])) continue;
		if (seen(L, &x, &y)) fig_item(picture, x, y, 0.0058f * size_(L, 3), yes(L, 4, true), i);
		return 0;
	}
	return oops(L, "item: no such item");
}
F(kiwi) { float x, y; if (seen(L, &x, &y)) fig_kiwi(picture, x, y, clampf(opt(L, 3, 0.17f), 0.01f, 1.0f), opt(L, 4, 0.0f)); return 0; }
F(rock) { float x, y; if (seen(L, &x, &y)) fig_rock(picture, x, y, clampf(opt(L, 3, 0.042f), 0.005f, 0.5f), opt(L, 4, 0.0f), clampf(opt(L, 5, 0.0f), -1.0f, 1.0f)); return 0; }

#define E(n) {#n, f_##n}
static const struct { const char *name; lua_CFunction f; } functions[] = {
	E(sin), E(cos), E(atan), E(sqrt), E(abs), E(exp), E(floor), E(ceil), E(min), E(max), E(clamp), E(mix), E(smooth), E(wrap), E(random), E(pick), E(ground), E(hop), E(bounce),
	E(next), E(pairs), E(ipairs), E(insert), E(remove),
	E(angle), E(true_angle), E(length), E(tip), E(push), E(set), E(release), E(stretch), E(home), E(numeral), E(loosen), E(carry), E(knock), E(shake), E(lean), E(shaken),
	E(burst), E(ring), E(sound), E(orb), E(new_orb), E(take_orb), E(finish),
	E(line), E(circle), E(ellipse), E(lines), E(giana), E(mario), E(dragon), E(kart), E(item), E(kiwi), E(rock),
};

/* ---- Lua's own stack: the Pico's has 2 KB. What a parser and a figure need, and the interrupts that come meanwhile */
#if PICO_ON_DEVICE
#define STACK (12 * 1024)
static uint8_t stack[STACK] __attribute__((aligned(8)));
void script_on_stack(void (*f)(void), void *top, void *bottom);
__asm__(".syntax unified\n.thumb\n.text\n.align 2\n.global script_on_stack\n.type script_on_stack, %function\n.thumb_func\nscript_on_stack:\n"
        "push {r4, r5, r6, lr}\n"
        "mrs r5, msplim\n"
        "mov r4, sp\n"
        "movs r3, #0\n"
        "msr msplim, r3\n"      /* no limit while it moves */
        "mov sp, r1\n"
        "msr msplim, r2\n"
        "blx r0\n"
        "movs r3, #0\n"
        "msr msplim, r3\n"
        "mov sp, r4\n"
        "msr msplim, r5\n"
        "pop {r4, r5, r6, pc}\n");
/* Lua's errors are longjmps, and the C library's setjmp asks for GCC's stack unwinder, 2.7 KB of RAM. Nobody unwinds here */
void __aeabi_unwind_cpp_pr0(void);
__attribute__((weak, used)) void __aeabi_unwind_cpp_pr0(void) {}
static void on_stack(void (*f)(void)) { script_on_stack(f, stack + STACK, stack); }
int script_stack(void) { int i = 0; while (i < STACK && !stack[i]) i++; return STACK - i; }   /* it starts as zeros */
#else
int script_stack(void) { return 0; }
static void on_stack(void (*f)(void)) { f(); }
#endif

/* What runs there */
static struct { const char *text, *f; size_t size; float dt; bool ok; } job;

static const char *read_text(lua_State *L, void *ud, size_t *size)
{
	(void)L;
	(void)ud;
	*size = job.size;
	job.size = 0;
	return *size ? job.text : NULL;
}
static int run_start(lua_State *L)
{
	for (size_t i = 0; i < sizeof functions / sizeof functions[0]; i++) {
		lua_pushcfunction(L, functions[i].f);
		lua_setglobal(L, functions[i].name);
	}
	const struct { const char *name; float x; } values[] = {{"R", CZ_R}, {"PI", 0.5f * SCOPE_TAU}, {"TAU", SCOPE_TAU}, {"GRAVITY", CZ_G}, {"FLOOR", -1.3f}};
	for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
		lua_pushnumber(L, values[i].x);
		lua_setglobal(L, values[i].name);
	}
	const struct scope_time *t = cz_time();
	const struct { const char *name; int x; } whole[] = {{"HOUR", 1}, {"MINUTE", 2}, {"SECOND", 3}, {"year", t->year}, {"month", t->month}, {"day", t->day}, {"weekday", t->wday}, {"hour", t->hour}, {"minute", t->min}, {"second", t->sec}};
	for (size_t i = 0; i < sizeof whole / sizeof whole[0]; i++) {
		lua_pushinteger(L, whole[i].x);
		lua_setglobal(L, whole[i].name);
	}
	lua_pushnumber(L, 0.0f);
	lua_setglobal(L, "t");
	if (lua_load(L, read_text, NULL, "=", "t") != LUA_OK) return lua_error(L);
	lua_call(L, 0, 0);
	if (lua_getglobal(L, "update") != LUA_TFUNCTION) return oops(L, "no function update(dt)");
	if (lua_getglobal(L, "draw") != LUA_TFUNCTION) return oops(L, "no function draw()");
	return 0;
}
static int run_frame(lua_State *L)
{
	lua_pushnumber(L, age);
	lua_setglobal(L, "t");
	lua_getglobal(L, job.f);
	lua_pushnumber(L, job.dt);
	lua_call(L, 1, 0);
	return 0;
}

static void run(void)
{
	const bool start = job.text != NULL;
	if (start) lua = lua_newstate(allocate, NULL);
	job.ok = false;
	if (!lua) {
		snprintf(error, sizeof error, "no memory");
		return;
	}
	steps = 0;
	limit = start ? STEPS_START : STEPS_FRAME;
	if (start) lua_gc(lua, LUA_GCINC, 120, 200, 0);   /* tidies up early: there is little of it */
	lua_sethook(lua, look, LUA_MASKCOUNT, STEPS_CHECK);
	lua_settop(lua, 0);
	lua_pushcfunction(lua, start ? run_start : run_frame);
	job.ok = lua_pcall(lua, 0, 0, 0) == LUA_OK;
	if (!start && steps > most_steps) most_steps = steps;
	if (!job.ok) {
		const char *s = lua_type(lua, -1) == LUA_TSTRING ? lua_tostring(lua, -1) : "an error";
		s += *s == ':';
		snprintf(error, sizeof error, "%s%s", *s >= '0' && *s <= '9' ? "line " : "", s);
	}
}

bool script_start(const char *name, const char *text, size_t size)
{
	script_end();
	snprintf(act, sizeof act, "%s", name);
	error[0] = 0;
	memory_fresh();
	most_steps = 0;
	most_used = 0;
	age = 0.0f;
	finished = drawing = false;
	job.text = text;
	job.size = size;
	on_stack(run);
	job.text = NULL;
	if (!job.ok) script_end();
	return job.ok;
}

static bool call(const char *f, float dt)
{
	if (!lua) return false;
	job.f = f;
	job.dt = dt;
	on_stack(run);
	if (!job.ok) script_end();
	return job.ok;
}
bool script_update(float dt)
{
	age += dt;
	return call("update", dt) && !finished && age < LONGEST;
}
void script_draw(struct scope_dl *dl)
{
	picture = dl;
	shapes = 0;
	drawing = true;
	call("draw", 0.0f);
	drawing = false;
}
/* Its memory is all that has to be given back */
void script_end(void) { lua = NULL; }
