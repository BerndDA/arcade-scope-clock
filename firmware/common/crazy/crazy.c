/*
 * CRAZY CLOCK, see crazy.h. Everything is in the dial's own coordinates (its middle 0, 0) until it is drawn. The time
 * is never changed: each hand has an offset to it, which an act pulls at and a spring takes back.
 */
#include "crazy.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "figures.h"
#include "smkdrivers.h"

#define R 0.80f                 /* the dial, and room for visitors on it and beside it */
#define CY (-0.10f)
#define R_NUM 0.655f
#define R_IN 0.72f              /* numerals bounce here */
#define G 1.7f
#define ORBS 6
#define ORB_R 0.03f
#define FX 14
#define PI 3.14159265f

enum { HOUR, MINUTE, SECOND, HANDS };
static const float length[HANDS] = {0.38f, 0.56f, 0.68f};

/* What a visitor needs; zeroed for each act */
struct bug { float a, r, hit; bool dead; };
struct visit {
	float x, y, vx, vy, f, turn;
	int driver, done, hits;
	bool left;                      /* it comes from the right, looks to the left */
	struct bug bug[6];
	struct { float x, y; int num; bool on; } bubble[3];
};
enum { HOME, LOOSE, HELD, BACK };
enum { GONE, ON_HAND, FALLS };
enum { BURST, RING, WORD };
static struct {
	struct { float off, v, target; bool pulled; } hand[HANDS];
	struct { float x, y, vx, vy, t; int state; } num[12];
	struct { float x, y, vx, vy, s, t, rest, wait; int state, hand; float side; } orb[ORBS];
	struct { float x, y, r, t, life; int kind; const char *word; } fx[FX];
	float sx, sy, svx, svy;         /* the dial's shaking */
	float next_orb, wait, at;       /* the act's time so far */
	int act, last, hour;
	struct scope_input was;
	struct visit v;
} g = {.act = -1, .last = -1, .hour = -1, .wait = 3.0f};
static bool sounds;

static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float smooth(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static float between(float a, float b) { return a + (b - a) * scope_randf(); }
static float wrap(float a) { return a - SCOPE_TAU * floorf(a / SCOPE_TAU + 0.5f); }
static void sfx(enum scope_sfx e) { if (sounds) scope_sfx(e); }
void crazy_sounds(bool on) { sounds = on; }
bool crazy_sounds_on(void) { return sounds; }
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
static void effect(int kind, float x, float y, float r, float life, const char *word)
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
	g.fx[at].word = word;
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
				effect(BURST, g.orb[i].x, g.orb[i].y, 0.03f, 0.35f, NULL);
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

/* ---- the acts. Each: what happens at time at (seconds), and what is seen of it. False: it is over */
/* The ground of those who come over the top: the dial, to its sides a slope down to the picture's edge */
#define EDGE 0.60f
static float ground(float x)
{
	const float a = fabsf(x);
	return a < EDGE ? sqrtf(R * R - x * x) : sqrtf(R * R - EDGE * EDGE) - (a - EDGE) * 0.75f;
}
static float hop(float t, float period, float height) { const float k = t / period - floorf(t / period); return 4.0f * height * k * (1.0f - k); }
/* Once, when the act comes to time when; n: which of its moments, in their order */
static bool moment(int n, float when)
{
	if (g.v.done != n || g.at < when) return false;
	g.v.done++;
	return true;
}
static float dir(void) { return g.v.left ? -1.0f : 1.0f; }

#define KART_U 0.0043f
static bool kart_update(float dt)
{
	struct visit *v = &g.v;
	const float d = dir();
	if (v->done == 0) {
		v->vx += 2.2f * dt;
		v->f += v->vx * dt;                 /* its way so far */
		v->x = d * (-1.75f + v->f);
		v->y = -0.12f;
		v->turn -= v->vx * dt / 0.03f;
		if (v->f < 1.75f - R - 0.14f) return true;
		v->done = 1;
		g.at = 0.0f;
		sfx(SCOPE_SFX_BIGBOOM);
		shake(d * 3.0f, 0.6f);
		effect(BURST, d * -R, 0.0f, 0.09f, 0.6f, NULL);
		effect(WORD, d * -0.80f, 0.66f, 0.13f, 0.9f, "BANG!");
		for (int i = 0; i < 12; i++) if (i % 6 == (v->left ? 3 : 9) % 6 || scope_randf() < 0.45f) loosen(i, d * between(0.3f, 1.2f), between(0.0f, 1.0f));
		loosen(v->left ? 3 : 9, d * 1.3f, 0.6f);
		let_go(SECOND, d * 14.0f);
		let_go(MINUTE, d * 5.0f);
		let_go(HOUR, d * -3.0f);
		v->vx = -d * 0.55f;
		v->vy = 1.1f;
		return true;
	}
	v->vy -= G * dt;                      /* back, up and down out of the picture, turning */
	v->x += v->vx * dt;
	v->y += v->vy * dt;
	v->turn += 9.0f * dt;
	return g.at < 5.0f;
}
static void kart_draw(struct scope_dl *dl)
{
	const struct visit *v = &g.v;
	if (v->y < -1.3f) return;
	const bool spins = v->done && ((int)(g.at * 7.0f) & 1);
	fig_kart(dl, v->x, v->y + CY, KART_U, v->left == spins, v->driver, v->turn);
	if (!v->done) for (int i = 0; i < 3; i++) {   /* its exhaust */
		const float k = g.at * 3.0f + (float)i / 3.0f, u = k - floorf(k);
		scope_circle(dl, v->x - dir() * (0.17f + 0.13f * u), v->y + CY + 0.05f + 0.05f * u, 0.01f + 0.02f * u, 0xFF);
	}
}

#define GIANA_U 0.0100f
static bool giana_update(float dt)
{
	struct visit *v = &g.v;
	const float t = g.at;
	(void)dt;
	if (t < 2.2f) v->x = -1.5f + 1.4f * t / 2.2f;
	else if (t < 3.0f) v->x = -0.1f + 0.1f * (t - 2.2f) / 0.8f;
	else if (t > 5.4f) v->x = (t - 5.4f) * 0.75f;
	v->y = ground(v->x) + (t < 2.2f || t > 5.4f ? hop(t, 0.55f, fabsf(v->x) > EDGE ? 0.12f : 0.05f) : t < 3.0f ? hop(t - 2.2f, 0.8f, 0.24f) : hop(t - 3.0f, 0.4f, 0.03f));
	if (moment(0, 2.2f)) sfx(SCOPE_SFX_JUMP);
	if (moment(1, 3.0f)) {                /* a stomp, and the top falls off */
		sfx(SCOPE_SFX_STOMP);
		shake(0.0f, -2.6f);
		effect(RING, 0.0f, R, 0.05f, 0.7f, NULL);
		loosen(0, between(-0.2f, 0.2f), 0.0f);
		loosen(11, -0.5f, 0.2f);
		loosen(1, 0.5f, 0.2f);
		let_go(SECOND, 5.0f);
		let_go(MINUTE, -2.5f);
	}
	if (moment(2, 3.5f)) effect(WORD, 0.52f, 0.86f, 0.10f, 1.4f, "HI HI");
	return t < 7.6f;
}
static void giana_draw(struct scope_dl *dl)
{
	const float t = g.at;
	const bool rocks = t > 3.0f && t < 5.4f;
	scope_giana(dl, g.v.x, g.v.y + CY, GIANA_U, !rocks || ((int)(t * 2.5f) & 1), t < 2.2f || t > 5.4f ? t * 16.0f : 0.0f, 0.0f,
	            rocks ? 0.9f + 0.7f * sinf(t * 15.7f) : 0.4f * sinf(t * 16.0f), rocks ? 1.0f + 0.06f * sinf(t * 20.0f) : 0.0f);
}

#define HERO_U 0.0085f
/* Where he holds the minute hand: behind its tip, to push it back */
static void hero_hold(const struct scope_time *t, float *x, float *y, bool *right)
{
	const float a = angle(MINUTE, t), l = length[MINUTE] * 0.92f, px = -cosf(a), py = sinf(a);   /* back in time */
	*x = sinf(a) * l - px * 0.075f;
	*y = cosf(a) * l - py * 0.10f - 0.10f;
	*right = px > 0.0f;
}
static bool hero_update(float dt, const struct scope_time *t)
{
	struct visit *v = &g.v;
	float x, y;
	bool right;
	if (v->done < 2) {
		hero_hold(t, &x, &y, &right);
		const float k = clampf(g.at / 1.1f, 0.0f, 1.0f), from = x < 0.0f ? -1.5f : 1.5f;
		v->x = from + (x - from) * k;
		v->y = y * k - 0.4f * (1.0f - k) + 2.2f * k * (1.0f - k);
		v->left = k < 1.0f ? from > 0.0f : !right;
		if (moment(0, 1.1f)) sfx(SCOPE_SFX_CRUMBLE);
		if (g.at > 1.1f) pull(MINUTE, -0.75f * smooth((g.at - 1.1f) / 2.6f) + 0.025f * sinf(g.at * 31.0f));
	}
	if (moment(1, 3.9f)) {                /* the clock has had enough */
		const float a = angle(MINUTE, t);
		sfx(SCOPE_SFX_SPRING);
		let_go(MINUTE, 11.0f);
		let_go(SECOND, 6.0f);
		shake(0.8f, 0.8f);
		effect(BURST, v->x, v->y + 0.12f, 0.06f, 0.5f, NULL);
		effect(WORD, 0.0f, 0.24f, 0.14f, 1.1f, "NOPE!");
		v->vx = cosf(a) * 1.9f;
		v->vy = -sinf(a) * 1.2f + 1.3f;
	}
	if (v->done == 2) {
		v->vy -= G * dt;
		v->x += v->vx * dt;
		v->y += v->vy * dt;
	}
	return g.at < 7.0f;
}
static void hero_draw(struct scope_dl *dl)
{
	const struct visit *v = &g.v;
	const float t = g.at;
	const int step = (int)(t * 12.0f) % 3;
	if (v->y < -1.3f) return;
	if (v->done == 2) fig_hero(dl, v->x, v->y + CY, HERO_U, (int)(t * 8.0f) & 1, 0x3E);
	else fig_hero(dl, v->x, v->y + CY, HERO_U, !v->left, t < 1.1f ? (t < 0.6f ? 0x0C : 0x24) : 0x04 + step);
	if (v->done == 1 && t > 1.6f) for (int i = 0; i < 2; i++) {   /* it's hard work */
		const float k = t * 1.7f + 0.5f * (float)i, u = k - floorf(k), s = i ? 1.0f : -1.0f;
		scope_ellipse(dl, v->x + s * (0.06f + 0.07f * u), v->y + CY + 0.24f + 0.05f * u - 0.16f * u * u, 0.006f, 0.011f, 0xFF);
	}
}

#define EMBER_U 0.0112f
static bool ember_update(float dt)
{
	struct visit *v = &g.v;
	const float t = g.at;
	const float stand = 0.30f;
	v->x = t < 2.0f ? 1.5f - (1.5f - stand) * t / 2.0f : t > 5.6f ? stand + (t - 5.6f) * 0.65f : stand;
	v->y = ground(v->x) + (t < 2.0f || t > 5.6f ? hop(t, 0.5f, 0.06f) : 0.0f);
	for (int i = 0; i < 3; i++) {
		if (moment(i, 2.3f + 0.9f * (float)i)) {
			v->bubble[i].on = true;
			v->bubble[i].x = v->x - 0.14f;
			v->bubble[i].y = v->y + 0.12f;
			v->bubble[i].num = (int)(scope_rand() % 12);
			for (int k = 0; k < 12 && (g.num[v->bubble[i].num].state != HOME || (i && v->bubble[i].num == v->bubble[i - 1].num) || v->bubble[i].num == v->bubble[0].num * (i == 2)); k++)
				v->bubble[i].num = (v->bubble[i].num + 5) % 12;
			sfx(SCOPE_SFX_RING);
		}
		if (!v->bubble[i].on) continue;
		const float since = t - 2.3f - 0.9f * (float)i;
		const int n = v->bubble[i].num;
		if (since < 1.2f) {              /* to its numeral */
			float x, y;
			home(n, &x, &y);
			const float k = fminf(1.0f, 4.0f * dt);
			v->bubble[i].x += (x - v->bubble[i].x) * k;
			v->bubble[i].y += (y - v->bubble[i].y) * k;
			continue;
		}
		if (g.num[n].state == HOME) g.num[n].state = HELD;
		v->bubble[i].y += 0.22f * dt;        /* and away with it */
		v->bubble[i].x += (0.12f * sinf(since * 3.0f) - 0.25f * v->bubble[i].x) * dt;
		if (g.num[n].state == HELD) {
			g.num[n].x = v->bubble[i].x;
			g.num[n].y = v->bubble[i].y;
		}
		if (since > 3.3f || v->bubble[i].y > 0.92f) {
			v->bubble[i].on = false;
			sfx(SCOPE_SFX_STOMP);
			effect(BURST, v->bubble[i].x, v->bubble[i].y, 0.05f, 0.35f, NULL);
			if (g.num[n].state == HELD) loosen(n, 0.0f, 0.1f);
		}
	}
	return t < 8.2f;
}
static void ember_act_draw(struct scope_dl *dl)
{
	const struct visit *v = &g.v;
	const float t = g.at, since = fmodf(t - 2.3f + 0.2f, 0.9f);
	const bool stands = t > 2.0f && t < 5.6f;
	if (v->x < 1.45f) fig_ember(dl, v->x, v->y + CY, EMBER_U, t > 5.6f, stands && t < 4.7f && since < 0.45f, stands ? 0.0f : t * 10.0f);
	for (int i = 0; i < 3; i++) {
		if (!v->bubble[i].on) continue;
		const float w = 0.006f * sinf(t * 7.0f + (float)i), r = fminf(0.095f, 0.03f + 0.1f * (t - 2.3f - 0.9f * (float)i));
		scope_ellipse(dl, v->bubble[i].x + g.sx, v->bubble[i].y + g.sy + CY, r + w, r - w, 0xFF);
		scope_ellipse(dl, v->bubble[i].x + g.sx, v->bubble[i].y + g.sy + CY, 0.7f * r, 0.7f * r, 0x02);
	}
}

/* The ghost behind the second hand */
static bool ghost_update(const struct scope_time *t)
{
	struct visit *v = &g.v;
	const float at = g.at, r = length[SECOND] * 0.86f;
	float gap = 0.45f;
	if (at < 2.6f) gap = 0.45f + 1.5f * (1.0f - smooth(at / 2.6f));
	if (moment(0, 2.6f)) {
		effect(WORD, 0.0f, -0.28f, 0.15f, 1.0f, "BOO!");
		sfx(SCOPE_SFX_DIE);
	}
	if (at >= 2.6f && at < 5.4f) {        /* it runs, twice round */
		const float k = (at - 2.6f) / 2.8f;
		pull(SECOND, 2.0f * SCOPE_TAU * smooth(k));
		g.hand[SECOND].off = g.hand[SECOND].target;
	}
	if (moment(1, 5.4f)) g.hand[SECOND].off = 0.0f;
	if (at >= 5.4f && at < 6.1f) pull(SECOND, -0.38f * smooth((at - 5.4f) / 0.2f));    /* and has had enough of it, too */
	if (moment(2, 6.1f)) {
		let_go(SECOND, 0.0f);
		effect(WORD, 0.0f, -0.28f, 0.12f, 0.9f, "BOO YOURSELF!");
		sfx(SCOPE_SFX_SHOT);
	}
	const float a = true_angle(SECOND, t) + (at < 5.4f ? g.hand[SECOND].off : 0.0f) - gap, away = at > 5.6f ? (at - 5.6f) * 1.1f : 0.0f;
	v->x = sinf(a) * (r + away);
	v->y = cosf(a) * (r + away) + 0.012f * sinf(at * 5.0f);
	v->left = at < 5.5f ? cosf(a) < 0.0f : cosf(a) > 0.0f;   /* it looks at the hand, later away */
	return at < 7.4f;
}
static void ghost_draw(struct scope_dl *dl)
{
	const float in = smooth(g.at / 0.8f);
	if (g.at < 6.9f) fig_item(dl, g.v.x, g.v.y + CY, 0.0070f * (0.3f + 0.7f * in), !g.v.left, 6);
}

/* CORE GUARD: the second hand is the turret */
#define BUGS 6
static bool guard_update(float dt, const struct scope_time *t)
{
	struct visit *v = &g.v;
	const float at = g.at;
	for (int i = 0; i < BUGS; i++) {
		struct bug *b = &v->bug[i];
		if (b->dead) continue;
		b->r -= 0.155f * dt * (i == BUGS - 1 ? 0.95f : 1.0f);
		const float due = 1.2f + 0.75f * (float)i;
		if (at > due - 0.5f && at < due + 0.25f) pull(SECOND, wrap(b->a - true_angle(SECOND, t)));
		if (i < BUGS - 1) {
			if (moment(i, due)) { sfx(SCOPE_SFX_SHOT); b->hit = due + (b->r - length[SECOND]) / 4.0f; }
			if (b->hit > 0.0f && at >= b->hit) {
				b->dead = true;
				effect(BURST, sinf(b->a) * b->r, cosf(b->a) * b->r, 0.06f, 0.5f, NULL);
				sfx(SCOPE_SFX_EXPLODE);
			}
		} else if (moment(i, due)) {
			sfx(SCOPE_SFX_CRUMBLE);           /* click: empty */
			effect(WORD, 0.0f, -0.28f, 0.12f, 0.8f, "CLICK");
		} else if (v->done > i && b->r < R + 0.06f) {
			b->dead = true;
			let_go(SECOND, 9.0f);
			shake(-sinf(b->a) * 2.4f, -cosf(b->a) * 2.4f);
			knock(sinf(b->a) * R_NUM, cosf(b->a) * R_NUM, 0.45f, -sinf(b->a), -cosf(b->a));
			effect(BURST, sinf(b->a) * R, cosf(b->a) * R, 0.1f, 0.6f, NULL);
			sfx(SCOPE_SFX_BIGBOOM);
			g.at = 20.0f;
		}
	}
	if (at >= 20.0f) return at < 23.5f;
	return true;
}
static void guard_draw(struct scope_dl *dl)
{
	const struct visit *v = &g.v;
	for (int i = 0; i < BUGS; i++) {
		const struct bug *b = &v->bug[i];
		const float x = sinf(b->a), y = cosf(b->a);
		if (b->dead) continue;
		fig_rock(dl, x * b->r, y * b->r + CY, 0.042f, g.at * (i & 1 ? 2.0f : -2.0f), -x);
		if (b->hit > 0.0f) {
			const float d = b->r - (b->hit - g.at) * 4.0f;
			scope_line(dl, x * (d - 0.09f), y * (d - 0.09f) + CY, x * d, y * d + CY);
		}
	}
	if (g.at < 20.0f) {
		const int k = (int)(g.at * 10.0f) & 7;
		scope_circle(dl, g.sx, g.sy + CY, 0.09f, (uint8_t)(0x77u << k | 0x77u >> (8 - k)));
	}
}

static bool shell_update(float dt)
{
	struct visit *v = &g.v;
	if (g.at < 6.0f && v->hits < 11) {
		const float vx = v->vx, vy = v->vy;
		v->x += v->vx * dt;
		v->y += v->vy * dt;
		if (g.at > 0.45f && inside(&v->x, &v->y, &v->vx, &v->vy, R - 0.08f, 1.0f)) {
			const float a = between(-0.5f, 0.5f), c = cosf(a), s = sinf(a), x = v->vx;
			v->vx = x * c - v->vy * s;
			v->vy = x * s + v->vy * c;
			shake(vx * 0.5f, vy * 0.5f);
			sfx(SCOPE_SFX_SHIELD);
			let_go((int)(scope_rand() % HANDS), between(-3.0f, 3.0f));
		}
		v->hits += knock(v->x, v->y, 0.15f, vx, vy);
		if (g.at + dt >= 6.0f || v->hits >= 11) {
			g.at = 10.0f;
			if (v->hits >= 6) effect(WORD, 0.0f, 0.2f, 0.17f, 1.6f, "STRIKE!");
			else effect(BURST, v->x, v->y, 0.08f, 0.5f, NULL);
			sfx(v->hits >= 6 ? SCOPE_SFX_CLEAR : SCOPE_SFX_EXPLODE);
		}
		return true;
	}
	v->vy -= G * dt;                      /* off it goes, forwards out of the picture */
	v->x += v->vx * dt * 0.6f;
	v->y += v->vy * dt * 0.6f;
	return g.at < 13.0f;
}
static void shell_draw(struct scope_dl *dl)
{
	const bool flat = (int)(g.at * 14.0f) & 1;
	if (g.v.y > -1.3f) fig_item(dl, g.v.x, g.v.y + CY, 0.0058f, flat, 4);
}

static bool banana_update(float dt, const struct scope_time *t)
{
	struct visit *v = &g.v;
	const float at = g.at;
	const int done = v->done;
	v->x = -1.6f + 1.45f * at;            /* the kart, over the top */
	v->turn -= 1.45f * dt / 0.03f;
	if (done == 0) {
		v->f = true_angle(SECOND, t) + 0.42f;   /* where it will lie: four seconds ahead */
		v->vx = v->x;
		v->vy = ground(v->x) + 0.05f;
	}
	moment(0, 1.1f);
	if (moment(1, 2.0f)) sfx(SCOPE_SFX_RING);
	if (v->done == 2 && wrap(angle(SECOND, t) - v->f) > -0.02f) {
		v->done = 3;
		g.at = 20.0f;
		sfx(SCOPE_SFX_SPRING);
		effect(WORD, 0.0f, -0.28f, 0.13f, 1.0f, "WHOOPS");
		effect(BURST, sinf(v->f) * 0.6f, cosf(v->f) * 0.6f, 0.05f, 0.5f, NULL);
	}
	if (g.at >= 20.0f && g.at < 22.2f) {    /* three times round, slower and slower */
		const float k = 1.0f - (g.at - 20.0f) / 2.2f;
		pull(SECOND, 3.0f * SCOPE_TAU * (1.0f - k * k * k));
		g.hand[SECOND].off = g.hand[SECOND].target;
	} else if (v->done == 3 && g.at >= 22.2f) {
		v->done = 4;
		g.hand[SECOND].off = 0.0f;
		let_go(SECOND, 2.5f);
		sfx(SCOPE_SFX_CHECK);
	}
	return v->done < 3 ? at < 12.0f : g.at < 24.5f;
}
static void banana_draw(struct scope_dl *dl, const struct scope_time *t)
{
	const struct visit *v = &g.v;
	if (g.at < 20.0f && v->x < 1.5f) fig_kart(dl, v->x, ground(v->x) + CY + 0.01f, KART_U, true, v->driver, v->turn);
	const float bx = sinf(v->f) * 0.60f, by = cosf(v->f) * 0.60f;
	if (v->done == 1 || v->done == 2) {
		const float k = smooth((g.at - 1.1f) / 0.9f);
		fig_item(dl, v->vx + (bx - v->vx) * k, v->vy + (by - v->vy) * k + 0.3f * k * (1.0f - k) + CY, 0.0048f, true, 3);
	} else if (v->done == 3) {
		const float u = g.at - 20.0f;         /* it flies */
		if (u < 1.2f) fig_item(dl, bx * (1.0f + 1.2f * u), by * (1.0f + 1.2f * u) + 0.8f * u - 1.2f * u * u + CY, 0.0048f, (int)(u * 9.0f) & 1, 3);
	} else if (v->done == 4) {
		const float a = angle(SECOND, t), x = sinf(a) * length[SECOND], y = cosf(a) * length[SECOND] + CY;
		for (int i = 0; i < 3; i++) {         /* dizzy */
			const float p = g.at * 6.0f + (float)i * SCOPE_TAU / 3.0f;
			scope_circle(dl, x + 0.09f * cosf(p), y + 0.03f * sinf(p), 0.011f, 0xFF);
		}
	}
}

#define KIWI_R 0.17f
static bool kiwi_act_update(float dt)
{
	struct visit *v = &g.v;
	v->vx = 0.42f + 0.25f * fabsf(v->x);
	v->x += v->vx * dt;
	v->turn -= v->vx * dt / KIWI_R;
	v->y = ground(v->x) + KIWI_R + hop(g.at, 0.7f, 0.015f);
	if (fabsf(v->x) < EDGE) g.svy -= 1.6f * dt * 10.0f;          /* it is heavy */
	for (int i = 0; i < 3; i++) if (v->done == i && v->x > -0.33f + 0.33f * (float)i) {   /* 11, 12, 1 */
		v->done++;
		loosen(11 + i, between(-0.2f, 0.4f), -0.2f);
		shake(0.0f, -1.2f);
		sfx(SCOPE_SFX_SQUISH);
	}
	if (v->done == 3 && v->x > 0.45f) {
		v->done = 4;
		effect(WORD, -0.42f, 0.98f, 0.10f, 1.2f, "KIWI!");
	}
	return v->x < 1.65f;
}
static void kiwi_act_draw(struct scope_dl *dl) { fig_kiwi(dl, g.v.x, g.v.y + CY, KIWI_R, g.v.turn); }

/* The full hour: all of them, with fireworks */
static bool parade_update(float dt)
{
	struct visit *v = &g.v;
	(void)dt;
	v->x = -1.5f + 0.42f * g.at;
	if (g.at > 0.8f + 0.9f * (float)v->done && v->done < 9) {
		const float a = between(-2.4f, 2.4f);
		v->done++;
		effect(v->done & 1 ? BURST : RING, sinf(a) * 0.45f, cosf(a) * 0.45f, 0.08f, 0.8f, NULL);
		sfx(SCOPE_SFX_RING);
	}
	return g.at < 11.8f;
}
static void parade_draw(struct scope_dl *dl)
{
	const float t = g.at;
	for (int i = 0; i < 4; i++) {
		const float x = g.v.x - 0.48f * (float)i, y = ground(x) + CY;
		if (x < -1.4f || x > 1.4f) continue;
		if (i == 0) scope_giana(dl, x, y + hop(t, 0.5f, 0.04f), GIANA_U, true, t * 11.0f, 0.0f, 0.9f + 0.5f * sinf(t * 12.0f), 0.0f);
		if (i == 1) fig_hero(dl, x, y, HERO_U, true, (int)(t * 7.0f) % 3);
		if (i == 2) fig_ember(dl, x, y, EMBER_U, true, false, t * 8.0f);
		if (i == 3) fig_kart(dl, x, y + 0.01f, KART_U, true, g.v.driver, -t * 14.0f);
	}
}

/* ---- all of it */
void crazy_act(int act)
{
	for (int h = 0; h < HANDS; h++) if (g.hand[h].pulled) {
		g.hand[h].off = wrap(g.hand[h].off);
		let_go(h, 0.0f);
	}
	for (int i = 0; i < 12; i++) if (g.num[i].state == HELD) loosen(i, 0.0f, 0.0f);
	memset(&g.v, 0, sizeof g.v);
	g.act = g.last = act;
	g.at = 0.0f;
	g.v.driver = (int)(scope_rand() & 7);
	g.v.left = act == CRAZY_KART && scope_randf() < 0.5f;
	if (act == CRAZY_GUARD) for (int i = 0; i < BUGS; i++) {
		g.v.bug[i].a = ((float)i * 2.6f + between(-0.3f, 0.3f));
		g.v.bug[i].r = 1.30f + 0.10f * (float)i;
	}
	if (act == CRAZY_SHELL) { g.v.x = -1.15f; g.v.y = 0.75f; g.v.vx = 2.1f; g.v.vy = between(-1.5f, -1.0f); }
	if (act == CRAZY_KIWI) g.v.x = -1.6f;
}

void crazy_reset(void)
{
	memset(&g, 0, sizeof g);
	g.act = g.last = g.hour = -1;
	g.wait = 3.0f;
}

void crazy_update(float dt, const struct scope_time *t, struct scope_input in)
{
	dt = clampf(dt, 0.0f, 0.05f);
	const bool fire = in.fire && !g.was.fire, left = in.left && !g.was.left, right = in.right && !g.was.right;
	g.was = in;
	parts_update(dt);
	orbs_update(dt, t);

	const int key = t->set && t->min == 0 && t->sec < 2 ? t->hour : -1;
	if (left || right) {
		const int from = g.last < 0 ? (left ? 0 : -1) : g.last;
		crazy_act((from + (left ? CRAZY_ACTS - 1 : 1)) % CRAZY_ACTS);
	} else if (key >= 0 && key != g.hour) {
		g.hour = key;
		crazy_act(CRAZY_PARADE);
	} else if (g.act < 0 && ((g.wait -= dt) < 0.0f || fire)) {
		int a;
		do a = (int)(scope_rand() % CRAZY_PARADE); while (a == g.last);
		crazy_act(a);
	}
	if (key < 0) g.hour = -1;
	if (g.act < 0) return;
	g.at += dt;
	bool on = false;
	switch (g.act) {
	case CRAZY_KART: on = kart_update(dt); break;
	case CRAZY_GIANA: on = giana_update(dt); break;
	case CRAZY_HERO: on = hero_update(dt, t); break;
	case CRAZY_EMBER: on = ember_update(dt); break;
	case CRAZY_GHOST: on = ghost_update(t); break;
	case CRAZY_GUARD: on = guard_update(dt, t); break;
	case CRAZY_SHELL: on = shell_update(dt); break;
	case CRAZY_BANANA: on = banana_update(dt, t); break;
	case CRAZY_KIWI: on = kiwi_act_update(dt); break;
	case CRAZY_PARADE: on = parade_update(dt); break;
	}
	if (!on) {
		g.act = -1;
		g.wait = between(3.0f, 8.0f);
		for (int h = 0; h < HANDS; h++) if (g.hand[h].pulled) let_go(h, 0.0f);
	}
}

static void hand(struct scope_dl *dl, int h, float a, float width, float tail)
{
	const float sx = sinf(a), sy = cosf(a), x = g.sx, y = g.sy + CY, l = length[h];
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

	scope_circle(dl, g.sx, g.sy + CY, R, 0xFF);
	for (int i = 0; i < 12; i++) {
		float x, y;
		num_place(i, &x, &y);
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
	switch (g.act) {
	case CRAZY_KART: kart_draw(dl); break;
	case CRAZY_GIANA: giana_draw(dl); break;
	case CRAZY_HERO: hero_draw(dl); break;
	case CRAZY_EMBER: ember_act_draw(dl); break;
	case CRAZY_GHOST: ghost_draw(dl); break;
	case CRAZY_GUARD: guard_draw(dl); break;
	case CRAZY_SHELL: shell_draw(dl); break;
	case CRAZY_BANANA: banana_draw(dl, t); break;
	case CRAZY_KIWI: kiwi_act_draw(dl); break;
	case CRAZY_PARADE: parade_draw(dl); break;
	}
	for (int i = 0; i < FX; i++) {
		if (g.fx[i].life <= 0.0f) continue;
		const float k = g.fx[i].t / g.fx[i].life, x = g.fx[i].x, y = g.fx[i].y + CY, r = g.fx[i].r;
		if (g.fx[i].kind == WORD) {
			scope_text(dl, g.fx[i].word, x, y + 0.03f * k, r * (0.5f + 0.5f * smooth(k * 6.0f)));
		} else if (g.fx[i].kind == RING) {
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
