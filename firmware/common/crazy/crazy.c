/*
 * CRAZY CLOCK, see crazy.h: the clock's parts and who comes when. What the visitors do is in the acts, Lua scripts
 * (acts/, script.c), which work on the parts through parts.h. Everything is in the dial's own coordinates (its middle
 * 0, 0) until it is drawn. The time is never changed: each hand has an offset to it, which an act pulls at and a
 * spring takes back.
 */
#include "crazy.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "parts.h"
#include "script.h"

#define R CZ_R
#define CY CZ_CY
#define R_NUM 0.655f
#define R_IN 0.72f              /* numerals bounce here */
#define G CZ_G
#define ORBS CZ_ORBS
#define ORB_R 0.03f
#define FX 14
#define PI 3.14159265f

enum { HOUR, MINUTE, SECOND, HANDS };   /* CZ_... */
static const float length[HANDS] = {0.38f, 0.56f, 0.68f};

enum { HOME, LOOSE, HELD, BACK };
enum { GONE, ON_HAND, FALLS };
enum { BURST = CZ_BURST, RING = CZ_RING };
static struct {
	struct { float off, v, target, longer; bool pulled; } hand[HANDS];   /* longer: 0 as long as it is */
	struct { float x, y, vx, vy, t; int state; } num[12];
	struct { float x, y, vx, vy, s, t, rest, wait; int state, hand; float side; } orb[ORBS];
	struct { float x, y, r, t, life; int kind; } fx[FX];
	float sx, sy, svx, svy;         /* the dial's shaking */
	float next_orb, wait;
	int act, last, hour, count;     /* count: the acts so far */
	int more, wanted;               /* acts from elsewhere; the one that was asked for, -1: none */
	float since;                    /* seconds since then */
	struct scope_time now;
	struct scope_input was;
} g = {.act = -1, .last = -1, .hour = -1, .wait = 3.0f, .wanted = -1};

static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float smooth(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static float between(float a, float b) { return a + (b - a) * scope_randf(); }
static float wrap(float a) { return a - SCOPE_TAU * floorf(a / SCOPE_TAU + 0.5f); }
static void sfx(enum scope_sfx e) { if (crazy_sounds_on()) scope_sfx(e); }
int crazy_now(void) { return g.act; }
float crazy_off(int hand) { return g.hand[hand].off; }
int crazy_away(void)
{
	int n = 0;
	for (int i = 0; i < 12; i++) n += g.num[i].state != HOME;
	return n;
}

/* ---- the clock's parts */
static float true_angle(int h, const struct scope_time *t)
{
	const float s = (float)t->sec + t->frac, m = (float)t->min + s / 60.0f;
	return (h == SECOND ? s / 60.0f : h == MINUTE ? m / 60.0f : ((float)(t->hour % 12) + m / 60.0f) / 12.0f) * SCOPE_TAU;
}
static float angle(int h, const struct scope_time *t) { return true_angle(h, t) + g.hand[h].off; }
static void pull(int h, float target) { g.hand[h].pulled = true; g.hand[h].target = target; }
static void let_go(int h, float v) { g.hand[h].pulled = false; g.hand[h].v = v; }

static void home(int i, float *x, float *y)
{
	const float a = (float)i / 12.0f * SCOPE_TAU;
	*x = sinf(a) * R_NUM;
	*y = cosf(a) * R_NUM;
}
static void loosen(int i, float vx, float vy)
{
	i = (i + 12) % 12;
	if (g.num[i].state == HOME || g.num[i].state == BACK) {
		if (g.num[i].state == HOME) home(i, &g.num[i].x, &g.num[i].y);
	} else if (g.num[i].state == LOOSE) return;
	g.num[i].state = LOOSE;
	g.num[i].t = between(-0.6f, 0.4f);
	g.num[i].vx = vx;
	g.num[i].vy = vy;
}
static void effect(int kind, float x, float y, float r, float life)
{
	int at = 0;
	for (int i = 0; i < FX; i++) {
		if (g.fx[i].life <= 0.0f) { at = i; break; }
		if (g.fx[i].t > g.fx[at].t) at = i;
	}
	g.fx[at].kind = kind;
	g.fx[at].x = x;
	g.fx[at].y = y;
	g.fx[at].r = r;
	g.fx[at].t = 0.0f;
	g.fx[at].life = life;
}
static void shake(float vx, float vy)
{
	g.svx += vx;
	g.svy += vy;
	for (int i = 0; i < ORBS; i++) {     /* who sits on a hand loses his hold */
		if (g.orb[i].state != ON_HAND) continue;
		g.orb[i].state = FALLS;
		g.orb[i].wait = 0.5f;
		g.orb[i].vx = vx * 0.3f + between(-0.4f, 0.4f);
		g.orb[i].vy = between(0.5f, 1.0f);
	}
}

/* Keeps x, y inside radius r and turns the speed round there. True: it touched */
static bool inside(float *x, float *y, float *vx, float *vy, float r, float bounce)
{
	const float d = sqrtf(*x * *x + *y * *y);
	if (d <= r || d < 0.001f) return false;
	const float nx = *x / d, ny = *y / d, out = *vx * nx + *vy * ny;
	*x = nx * r;
	*y = ny * r;
	if (out > 0.0f) {
		*vx -= (1.0f + bounce) * out * nx;
		*vy -= (1.0f + bounce) * out * ny;
	}
	return true;
}

static void parts_update(float dt)
{
	for (int h = 0; h < HANDS; h++) {
		if (g.hand[h].pulled) {
			g.hand[h].off += (g.hand[h].target - g.hand[h].off) * fminf(1.0f, 14.0f * dt);
			g.hand[h].v = 0.0f;
			continue;
		}
		g.hand[h].v += (-70.0f * g.hand[h].off - 5.0f * g.hand[h].v) * dt;
		g.hand[h].off += g.hand[h].v * dt;
		if (fabsf(g.hand[h].off) < 0.0015f && fabsf(g.hand[h].v) < 0.03f) g.hand[h].off = g.hand[h].v = 0.0f;
	}
	g.svx += (-420.0f * g.sx - 13.0f * g.svx) * dt;
	g.svy += (-420.0f * g.sy - 13.0f * g.svy) * dt;
	g.sx = clampf(g.sx + g.svx * dt, -0.12f, 0.12f);
	g.sy = clampf(g.sy + g.svy * dt, -0.12f, 0.12f);
	for (int i = 0; i < 12; i++) {
		if (g.num[i].state == LOOSE) {
			g.num[i].t += dt;
			g.num[i].vy -= G * dt;
			g.num[i].x += g.num[i].vx * dt;
			g.num[i].y += g.num[i].vy * dt;
			if (inside(&g.num[i].x, &g.num[i].y, &g.num[i].vx, &g.num[i].vy, R_IN, 0.5f)) g.num[i].vx *= 1.0f - 2.0f * dt;
			if (g.num[i].t > 3.2f) {
				g.num[i].state = BACK;
				g.num[i].t = 0.0f;
				sfx(SCOPE_SFX_JUMP);
			}
		} else if (g.num[i].state == BACK && (g.num[i].t += dt / 0.7f) >= 1.0f) {
			g.num[i].state = HOME;
		}
	}
	for (int i = 0; i < FX; i++) if (g.fx[i].life > 0.0f && (g.fx[i].t += dt) >= g.fx[i].life) g.fx[i].life = 0.0f;
}

static void num_place(int i, float *x, float *y)
{
	home(i, x, y);
	if (g.num[i].state == HOME) return;
	if (g.num[i].state == BACK) {        /* one jump */
		const float k = smooth(g.num[i].t);
		*x = g.num[i].x + (*x - g.num[i].x) * k;
		*y = g.num[i].y + (*y - g.num[i].y) * k + 0.5f * k * (1.0f - k);
		return;
	}
	*x = g.num[i].x;
	*y = g.num[i].y;
}

/* ---- the orbs */
static void orbs_update(float dt, const struct scope_time *t)
{
	if ((g.next_orb -= dt) < 0.0f) {     /* one falls in from above, onto a hand if there is one below */
		g.next_orb = between(1.2f, 4.0f);
		for (int i = 0; i < ORBS; i++) {
			if (g.orb[i].state != GONE) continue;
			const int h = (int)(scope_rand() % HANDS);
			const float a = angle(h, t), x = sinf(a) * length[h] * between(0.35f, 0.9f);
			memset(&g.orb[i], 0, sizeof g.orb[i]);
			g.orb[i].state = FALLS;
			g.orb[i].x = x;
			g.orb[i].y = sqrtf(0.75f * 0.75f - x * x);
			break;
		}
	}
	for (int i = 0; i < ORBS; i++) {
		if (g.orb[i].state == GONE) continue;
		g.orb[i].t += dt;
		g.orb[i].wait -= dt;
		if (g.orb[i].state == ON_HAND) {
			const int h = g.orb[i].hand;
			const float a = angle(h, t), dx = sinf(a), dy = cosf(a), nx = -dy * g.orb[i].side, ny = dx * g.orb[i].side;
			float *s = &g.orb[i].s, *v = &g.orb[i].vx;      /* along the hand */
			*v += (-G * 0.75f * dy + 0.12f * g.orb[i].side - 0.35f * *v) * dt;
			*s += *v * dt;
			g.hand[h].v += 3.0f * *s / length[h] * dx * dt;  /* it is heavy: the hand gives a little */
			g.orb[i].x = dx * *s + nx * ORB_R;
			g.orb[i].y = dy * *s + ny * ORB_R;
			if (*s > length[h] || *s < 0.0f || ny < -0.15f) {
				const float along = *v;
				g.orb[i].state = FALLS;
				g.orb[i].wait = 0.3f;
				g.orb[i].vx = dx * along;
				g.orb[i].vy = dy * along + 0.25f;
			}
			continue;
		}
		g.orb[i].vy -= G * dt;
		g.orb[i].x += g.orb[i].vx * dt;
		g.orb[i].y += g.orb[i].vy * dt;
		if (inside(&g.orb[i].x, &g.orb[i].y, &g.orb[i].vx, &g.orb[i].vy, R - ORB_R, 0.55f)) g.orb[i].vx *= 1.0f - 0.8f * dt;
		for (int h = 0; h < HANDS && g.orb[i].wait <= 0.0f; h++) {
			const float a = angle(h, t), dx = sinf(a), dy = cosf(a), side = dx < 0.0f ? -1.0f : 1.0f;
			const float s = g.orb[i].x * dx + g.orb[i].y * dy, q = (-g.orb[i].x * dy + g.orb[i].y * dx) * side;
			if (fabsf(dx) < 0.12f || s < 0.03f || s > length[h] - 0.01f || q < -0.02f || q > ORB_R + 0.012f) continue;
			if ((-g.orb[i].vx * dy + g.orb[i].vy * dx) * side > 0.0f) continue;
			g.hand[h].v += clampf(-g.orb[i].vy, 0.0f, 1.5f) * 0.5f * side * s / length[h];
			g.orb[i].vx = g.orb[i].vx * dx + g.orb[i].vy * dy;
			g.orb[i].state = ON_HAND;
			g.orb[i].hand = h;
			g.orb[i].side = side;
			g.orb[i].s = s;
			break;
		}
		/* at rest on the ground: it jumps for the hands, in the end it has had enough */
		const float speed = fabsf(g.orb[i].vx) + fabsf(g.orb[i].vy);
		g.orb[i].rest = speed < 0.22f && g.orb[i].y < -0.5f ? g.orb[i].rest + dt : 0.0f;
		if (g.orb[i].state == FALLS && g.orb[i].rest > 0.5f) {
			g.orb[i].rest = 0.0f;
			if (g.orb[i].t > 14.0f) {
				g.orb[i].state = GONE;
				effect(BURST, g.orb[i].x, g.orb[i].y, 0.03f, 0.35f);
				continue;
			}
			g.orb[i].vy = between(1.2f, 2.0f);
			g.orb[i].vx = between(-0.5f, 0.5f);
		}
	}
}
/* Whoever is near x, y is hit */
static int knock(float x, float y, float reach, float vx, float vy)
{
	int n = 0;
	for (int i = 0; i < 12; i++) {
		float a, b;
		if (g.num[i].state != HOME) continue;
		home(i, &a, &b);
		if ((a - x) * (a - x) + (b - y) * (b - y) > reach * reach) continue;
		loosen(i, vx * 0.6f + between(-0.3f, 0.3f), vy * 0.6f + between(0.2f, 0.7f));
		n++;
	}
	for (int i = 0; i < ORBS; i++) {
		if (g.orb[i].state == GONE || g.orb[i].wait > 0.2f) continue;
		const float a = g.orb[i].x - x, b = g.orb[i].y - y;
		if (a * a + b * b > reach * reach) continue;
		g.orb[i].state = FALLS;
		g.orb[i].wait = 0.4f;
		g.orb[i].vx = vx * 0.8f;
		g.orb[i].vy = vy * 0.8f + 0.5f;
	}
	return n;
}

/* ---- for the acts, see parts.h */
float cz_angle(int h) { return angle(h, &g.now); }
float cz_true(int h) { return true_angle(h, &g.now); }
float cz_length(int h) { return length[h] * (1.0f + g.hand[h].longer); }
void cz_push(int h, float off) { pull(h, clampf(off, -50.0f, 50.0f)); }
void cz_set(int h, float off) { cz_push(h, off); g.hand[h].off = g.hand[h].target; }
void cz_release(int h, float v) { let_go(h, clampf(v, -40.0f, 40.0f)); }
void cz_stretch(int h, float k) { g.hand[h].longer = clampf(k, 0.05f, 1.6f) - 1.0f; }
const struct scope_time *cz_time(void) { return &g.now; }
void cz_home(int i, float *x, float *y) { home(i, x, y); }
int cz_num(int i, float *x, float *y) { num_place(i, x, y); return g.num[i].state == HOME ? CZ_HOME : g.num[i].state == HELD ? CZ_HELD : CZ_LOOSE; }
void cz_loosen(int i, float vx, float vy) { loosen(i, vx, vy); }
void cz_carry(int i, float x, float y) { g.num[i].state = HELD; g.num[i].x = x; g.num[i].y = y; }
int cz_knock(float x, float y, float reach, float vx, float vy) { return knock(x, y, reach, vx, vy); }
void cz_shake(float vx, float vy) { shake(clampf(vx, -8.0f, 8.0f), clampf(vy, -8.0f, 8.0f)); }
void cz_shaken(float *x, float *y) { *x = g.sx; *y = g.sy; }
void cz_lean(float ax, float ay) { g.svx += clampf(ax, -80.0f, 80.0f); g.svy += clampf(ay, -80.0f, 80.0f); }
void cz_effect(int kind, float x, float y, float r, float life) { effect(kind, x, y, r, life); }
void cz_sound(int e) { sfx((enum scope_sfx)e); }
bool cz_bounce(float *x, float *y, float *vx, float *vy, float r, float bounce) { return inside(x, y, vx, vy, r, bounce); }
bool cz_orb(int i, float *x, float *y)
{
	*x = g.orb[i].x;
	*y = g.orb[i].y;
	return g.orb[i].state != GONE;
}
void cz_orb_gone(int i) { g.orb[i].state = GONE; }
bool cz_orb_new(float x, float y, float vx, float vy)
{
	for (int i = 0; i < ORBS; i++) {
		if (g.orb[i].state != GONE) continue;
		memset(&g.orb[i], 0, sizeof g.orb[i]);
		g.orb[i].state = FALLS;
		g.orb[i].x = x;
		g.orb[i].y = y;
		g.orb[i].vx = vx;
		g.orb[i].vy = vy;
		g.orb[i].wait = 0.15f;
		return true;
	}
	return false;
}

/* ---- all of it */
/* Whatever an act has left behind goes back */
static void act_over(void)
{
	for (int h = 0; h < HANDS; h++) {
		if (g.hand[h].pulled) {
			g.hand[h].off = wrap(g.hand[h].off);
			let_go(h, 0.0f);
		}
		g.hand[h].longer = 0.0f;
	}
	for (int i = 0; i < 12; i++) if (g.num[i].state == HELD) loosen(i, 0.0f, 0.0f);
	script_end();
	g.act = -1;
}
static void act_starts(int act, const char *name, const char *text, size_t size)
{
	act_over();
	g.last = act;
	g.wanted = -1;
	g.count++;
	if (script_start(name, text, size)) g.act = act;
	else g.wait = 2.0f;
}

void crazy_act(int act)
{
	if (act >= CRAZY_ACTS) {   /* from elsewhere: when it is here */
		act_over();
		g.last = g.wanted = act;
		g.since = 0.0f;
	} else act_starts(act, crazy_acts[act].name, crazy_acts[act].text, crazy_acts[act].size);
}
void crazy_more(int n) { g.more = n; }
int crazy_wanted(void) { return g.wanted < 0 ? -1 : g.wanted - CRAZY_ACTS; }
void crazy_give(const char *name, const char *text, size_t size)
{
	if (g.wanted < 0) return;
	if (text) act_starts(g.wanted, name, text, size);
	else {
		g.wanted = -1;
		g.wait = 0.5f;
	}
}
int crazy_count(void) { return g.count; }
const char *crazy_name(void) { return script_name(); }
const char *crazy_error(void) { return script_error(); }

void crazy_reset(void)
{
	script_end();
	memset(&g, 0, sizeof g);
	g.act = g.last = g.hour = g.wanted = -1;
	g.wait = 3.0f;
}

void crazy_update(float dt, const struct scope_time *t, struct scope_input in)
{
	dt = clampf(dt, 0.0f, 0.05f);
	const bool fire = in.fire && !g.was.fire, left = in.left && !g.was.left, right = in.right && !g.was.right;
	g.was = in;
	g.now = *t;
	parts_update(dt);
	orbs_update(dt, t);

	const int key = t->set && t->min == 0 && t->sec < 2 ? t->hour : -1, all = CRAZY_ACTS + g.more;
	if (left || right) {
		const int from = g.last < 0 ? (left ? 0 : -1) : g.last;
		crazy_act((from + (left ? all - 1 : 1)) % all);
	} else if (key >= 0 && key != g.hour) {
		g.hour = key;
		crazy_act(CRAZY_PARADE);
	} else if (g.wanted >= 0) {
		if ((g.since += dt) > 8.0f) crazy_give(NULL, NULL, 0);   /* it doesn't come */
	} else if (g.act < 0 && ((g.wait -= dt) < 0.0f || fire)) {
		int a;
		const bool other = g.more && (scope_rand() & 1);     /* every second one, however few there are */
		do a = other ? CRAZY_ACTS + (int)(scope_rand() % (unsigned)g.more) : (int)(scope_rand() % CRAZY_PARADE); while (a == g.last && !(other && g.more == 1));
		crazy_act(a);
	}
	if (key < 0) g.hour = -1;
	if (g.act < 0) return;
	if (script_update(dt)) return;
	act_over();
	g.wait = between(3.0f, 8.0f);
}

static void hand(struct scope_dl *dl, int h, float a, float width, float tail)
{
	const float sx = sinf(a), sy = cosf(a), x = g.sx, y = g.sy + CY, l = cz_length(h);
	if (width <= 0.0f) {
		scope_line(dl, x - sx * tail, y - sy * tail, x + sx * l, y + sy * l);
		return;
	}
	const float mx = sx * l * 0.3f, my = sy * l * 0.3f, nx = -sy * width, ny = sx * width;
	for (int i = -1; i <= 1; i += 2) {
		const float s = (float)i;
		scope_line(dl, x, y, x + mx + s * nx, y + my + s * ny);
		scope_line(dl, x + mx + s * nx, y + my + s * ny, x + sx * l, y + sy * l);
	}
}

void crazy_draw(struct scope_dl *dl, const struct scope_time *t)
{
	char s[8];

	g.now = *t;
	scope_circle(dl, g.sx, g.sy + CY, R, 0xFF);
	for (int i = 0; i < 12; i++) {
		float x, y;
		num_place(i, &x, &y);
		if (fabsf(x) > 1.35f || fabsf(y) > 1.35f) continue;   /* somebody has it */
		snprintf(s, sizeof s, "%d", i ? i : 12);
		scope_text(dl, s, x + g.sx, y + g.sy + CY, 0.105f);
	}
	if (!t->set) scope_text(dl, "SET TIME", g.sx, g.sy + CY - 0.3f, 0.07f);
	hand(dl, HOUR, angle(HOUR, t), 0.035f, 0.0f);
	hand(dl, MINUTE, angle(MINUTE, t), 0.022f, 0.0f);
	hand(dl, SECOND, angle(SECOND, t), 0.0f, 0.12f);
	scope_circle(dl, g.sx, g.sy + CY, 0.028f, 0xFF);
	for (int i = 0; i < ORBS; i++) {
		if (g.orb[i].state == GONE) continue;
		const bool falls = g.orb[i].state == FALLS;
		const float x = g.orb[i].x + g.sx, y = g.orb[i].y + g.sy + CY, k = falls ? clampf(fabsf(g.orb[i].vy) * 0.12f, 0.0f, 0.2f) : -0.08f;
		const float look = clampf((falls ? g.orb[i].vx : g.orb[i].vx * sinf(angle(g.orb[i].hand, t))) * 3.0f, -1.0f, 1.0f);
		scope_ellipse(dl, x, y, ORB_R * (1.0f - k), ORB_R * (1.0f + k), 0xFF);
		scope_circle(dl, x + look * 0.012f, y + 0.007f, 0.008f, 0xFF);
	}
	if (g.act >= 0) script_draw(dl);
	for (int i = 0; i < FX; i++) {
		if (g.fx[i].life <= 0.0f) continue;
		const float k = g.fx[i].t / g.fx[i].life, x = g.fx[i].x, y = g.fx[i].y + CY, r = g.fx[i].r;
		if (g.fx[i].kind == RING) {
			scope_circle(dl, x, y, r * (1.0f + 3.0f * k), 0xFF);
			if (k > 0.3f) scope_circle(dl, x, y, r * (0.4f + 2.2f * (k - 0.3f)), 0xFF);
		} else {
			for (int j = 0; j < 8; j++) {
				const float a = ((float)j + 0.3f * (float)i) * PI / 4.0f, r0 = r * (0.5f + 2.2f * k), r1 = r0 + r * (1.0f - k);
				scope_line(dl, x + cosf(a) * r0, y + sinf(a) * r0, x + cosf(a) * r1, y + sinf(a) * r1);
			}
		}
	}
}
