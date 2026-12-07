/*
 * CORE GUARD: a turret circles the core and shoots the rocks that fall in.
 * Eight shield segments protect the core. See game.h.
 *
 * The random numbers are drawn in a fixed order (the simulator's check
 * compares this with the former JavaScript version on the same sequence):
 * keep each scope_randf() call in its own statement.
 */
#include "game.h"

#include <math.h>
#include <stdio.h>

#define TURRET_R 0.34f
#define SHIELD_R 0.17f
#define MAX_SHOTS 5
#define MAX_ROCKS 64
#define MAX_FX 32
#define MAX_BORN 16

enum state { ATTRACT, PLAY, OVER };

struct shot { float x, y, vx, vy; bool dead; };
struct rock { float x, y, vx, vy, r, rot, spin; bool dead; };
struct fx { float x, y, r, t, life, a; int n; };

static struct {
	enum state state;
	bool attract, alive, core_alive, fire_prev;
	int score, wave, kills;
	uint8_t shield;
	float turret, spawn_t, cool, over_t, t;
	int nshots, nrocks, nfx;
	struct shot shots[MAX_SHOTS];
	struct rock rocks[MAX_ROCKS];
	struct fx fx[MAX_FX];
} g;

static float rnd(float a, float b) { return a + scope_randf() * (b - a); }

static float wrap_angle(float a)
{
	while (a > 3.14159265f) {
		a -= SCOPE_TAU;
	}
	while (a < -3.14159265f) {
		a += SCOPE_TAU;
	}
	return a;
}

/* The shield octant a point lies in (the clock's octant numbering) */
static int octant_of(float x, float y)
{
	float p = atan2f(y, -x);
	if (p < 0.0f) {
		p += SCOPE_TAU;
	}
	return (int)floorf(p / (SCOPE_TAU / 8.0f)) & 7;
}

void core_guard_reset(bool attract)
{
	g.attract = attract;
	g.state = attract ? ATTRACT : PLAY;
	g.score = 0;
	g.shield = 0xFF;
	g.turret = -SCOPE_TAU / 4.0f;
	g.nshots = g.nrocks = g.nfx = 0;
	g.spawn_t = 0.8f;
	g.wave = 1;
	g.kills = 0;
	g.cool = 0.0f;
	g.over_t = 0.0f;
	g.t = 0.0f;
	g.alive = g.core_alive = true;
	g.fire_prev = false;
}

static void ev(enum scope_sfx e)
{
	if (g.state != ATTRACT) {
		scope_sfx(e);
	}
}

static void boom(float x, float y, float r, int n)
{
	float a = rnd(0.0f, SCOPE_TAU);
	if (g.nfx < MAX_FX) {
		g.fx[g.nfx++] = (struct fx){ x, y, r, 0.0f, 0.55f, a, n };
	}
}

static void game_over(void)
{
	if (g.state != OVER) {
		g.state = OVER;
		g.over_t = 0.0f;
	}
}

/* Attract mode: aim at the nearest rock, fire when lined up */
static struct scope_input ai(void)
{
	struct scope_input in = { false, false, false };
	const struct rock *best = 0;
	float bd = 1e9f;
	for (int i = 0; i < g.nrocks; i++) {
		float d = hypotf(g.rocks[i].x, g.rocks[i].y);
		if (d < bd && d < 1.25f) {
			bd = d;
			best = &g.rocks[i];
		}
	}
	if (!best) {
		return in;
	}
	float diff = wrap_angle(atan2f(best->y, best->x) - g.turret);
	in.left = diff > 0.05f;
	in.right = diff < -0.05f;
	in.fire = fabsf(diff) < 0.12f;
	return in;
}

void core_guard_update(float dt, struct scope_input input)
{
	g.t += dt;
	bool fire_edge = input.fire && !g.fire_prev;
	g.fire_prev = input.fire;
	if (g.state == ATTRACT && fire_edge) {
		core_guard_reset(false);
		ev(SCOPE_SFX_START);
		return;
	}
	if (g.state == OVER) {
		g.over_t += dt;
		if (g.over_t > 1.5f && fire_edge) {
			core_guard_reset(false);
			ev(SCOPE_SFX_START);
			return;
		}
		if (g.over_t > (g.attract ? 3.0f : 10.0f)) {
			core_guard_reset(true);
			return;
		}
	}
	struct scope_input none = { false, false, false };
	struct scope_input in = g.state == ATTRACT ? ai() : g.state == PLAY ? input : none;
	if (in.left) {
		g.turret += 3.2f * dt;
	}
	if (in.right) {
		g.turret -= 3.2f * dt;
	}
	g.cool -= dt;
	if (in.fire && g.alive && g.cool <= 0.0f && g.nshots < MAX_SHOTS) {
		float c = cosf(g.turret), s = sinf(g.turret);
		g.shots[g.nshots++] = (struct shot){ c * (TURRET_R + 0.07f), s * (TURRET_R + 0.07f), c * 1.6f, s * 1.6f, false };
		g.cool = 0.17f;
		ev(SCOPE_SFX_SHOT);
	}
	int n = 0;
	for (int i = 0; i < g.nshots; i++) {
		struct shot *s = &g.shots[i];
		s->x += s->vx * dt;
		s->y += s->vy * dt;
		if (hypotf(s->x, s->y) < 1.5f) {
			g.shots[n++] = *s;
		}
	}
	g.nshots = n;

	g.spawn_t -= dt;
	if (g.spawn_t <= 0.0f) {
		float a = rnd(0.0f, SCOPE_TAU);
		float sp = 0.1f + 0.015f * (float)g.wave + rnd(0.0f, 0.05f);
		float dev = rnd(-0.35f, 0.35f);
		float rot = rnd(0.0f, SCOPE_TAU);
		float spin = rnd(-3.0f, 3.0f);
		if (g.nrocks < MAX_ROCKS) {
			g.rocks[g.nrocks++] = (struct rock){ cosf(a) * 1.45f, sinf(a) * 1.45f, -cosf(a + dev) * sp,
							     -sinf(a + dev) * sp, 0.08f, rot, spin, false };
		}
		float k = rnd(0.7f, 1.3f);
		g.spawn_t = fmaxf(0.6f, 2.6f - (float)g.wave * 0.15f) * k;
	}
	for (int i = 0; i < g.nrocks; i++) {
		struct rock *r = &g.rocks[i];
		float d = hypotf(r->x, r->y);
		if (d == 0.0f) {
			d = 1.0f;
		}
		r->vx -= r->x / d * 0.02f * dt;   /* the core pulls */
		r->vy -= r->y / d * 0.02f * dt;
		r->x += r->vx * dt;
		r->y += r->vy * dt;
		r->rot += r->spin * dt;
	}

	/* Shots against rocks. A rock already hit can be hit again in the same frame. */
	struct rock born[MAX_BORN];
	int nborn = 0;
	for (int i = 0; i < g.nrocks; i++) {
		struct rock *r = &g.rocks[i];
		for (int j = 0; j < g.nshots; j++) {
			struct shot *s = &g.shots[j];
			if (s->dead || hypotf(s->x - r->x, s->y - r->y) >= r->r + 0.02f) {
				continue;
			}
			s->dead = r->dead = true;
			if (g.state == PLAY || g.state == ATTRACT) {
				g.score += r->r > 0.06f ? 20 : 50;
			}
			boom(r->x, r->y, r->r, 4);
			ev(SCOPE_SFX_EXPLODE);
			if (r->r > 0.06f) {
				/* A big rock splits in two, sideways */
				float d = hypotf(r->vx, r->vy);
				if (d == 0.0f) {
					d = 1.0f;
				}
				float px = -r->vy / d * 0.12f, py = r->vx / d * 0.12f;
				for (int sg = 1; sg >= -1; sg -= 2) {
					float spin = rnd(-5.0f, 5.0f);
					if (nborn < MAX_BORN) {
						born[nborn++] = (struct rock){ r->x, r->y, r->vx + px * (float)sg, r->vy + py * (float)sg,
									       0.045f, r->rot, spin, false };
					}
				}
			} else if (++g.kills % 12 == 0) {
				g.wave++;
				ev(SCOPE_SFX_WAVE);
				for (int k = 0; k < 8; k++) {   /* one shield segment back */
					if (!(g.shield >> k & 1)) {
						g.shield |= (uint8_t)(1u << k);
						break;
					}
				}
			}
		}
	}
	/* Rocks against shield, core and turret */
	for (int i = 0; i < g.nrocks; i++) {
		struct rock *r = &g.rocks[i];
		if (r->dead) {
			continue;
		}
		float d = hypotf(r->x, r->y);
		float tx = cosf(g.turret) * TURRET_R, ty = sinf(g.turret) * TURRET_R;
		if (g.core_alive && d < SHIELD_R + r->r) {
			r->dead = true;
			int k = octant_of(r->x, r->y);
			if (g.shield >> k & 1) {
				g.shield &= (uint8_t)~(1u << k);
				boom(r->x, r->y, r->r, 4);
				ev(SCOPE_SFX_SHIELD);
			} else {
				boom(0.0f, 0.0f, 0.2f, 8);
				ev(SCOPE_SFX_BIGBOOM);
				g.core_alive = false;
				g.alive = false;
				game_over();
			}
		} else if (g.alive && hypotf(r->x - tx, r->y - ty) < r->r + 0.04f) {
			r->dead = true;
			g.alive = false;
			ev(SCOPE_SFX_BIGBOOM);
			boom(r->x, r->y, r->r, 4);
			boom(tx, ty, 0.12f, 6);
			game_over();
		}
	}
	n = 0;
	for (int i = 0; i < g.nshots; i++) {
		if (!g.shots[i].dead) {
			g.shots[n++] = g.shots[i];
		}
	}
	g.nshots = n;
	n = 0;
	for (int i = 0; i < g.nrocks; i++) {
		if (!g.rocks[i].dead && hypotf(g.rocks[i].x, g.rocks[i].y) < 2.0f) {
			g.rocks[n++] = g.rocks[i];
		}
	}
	for (int i = 0; i < nborn && n < MAX_ROCKS; i++) {
		g.rocks[n++] = born[i];
	}
	g.nrocks = n;
	n = 0;
	for (int i = 0; i < g.nfx; i++) {
		g.fx[i].t += dt;
		if (g.fx[i].t < g.fx[i].life) {
			g.fx[n++] = g.fx[i];
		}
	}
	g.nfx = n;
}

void core_guard_draw(struct scope_dl *dl)
{
	if (g.core_alive) {
		scope_circle(dl, 0.0f, 0.0f, 0.055f + 0.01f * sinf(g.t * 6.0f), 0xFF);
		if (g.shield) {
			scope_circle(dl, 0.0f, 0.0f, SHIELD_R, g.shield);
		}
	}
	if (g.alive) {
		float c = cosf(g.turret), s = sinf(g.turret);
		float tx = c * (TURRET_R + 0.07f), ty = s * (TURRET_R + 0.07f);
		float bx = c * (TURRET_R - 0.02f), by = s * (TURRET_R - 0.02f);
		float b1x = bx - s * 0.045f, b1y = by + c * 0.045f, b2x = bx + s * 0.045f, b2y = by - c * 0.045f;
		scope_line(dl, b1x, b1y, tx, ty);
		scope_line(dl, tx, ty, b2x, b2y);
		scope_line(dl, b2x, b2y, b1x, b1y);
	}
	for (int i = 0; i < g.nshots; i++) {
		const struct shot *s = &g.shots[i];
		float d = hypotf(s->vx, s->vy);
		scope_line(dl, s->x, s->y, s->x - s->vx / d * 0.05f, s->y - s->vy / d * 0.05f);
	}
	for (int i = 0; i < g.nrocks; i++) {
		const struct rock *r = &g.rocks[i];
		if (hypotf(r->x, r->y) > 1.3f) {
			continue;
		}
		scope_circle(dl, r->x, r->y, r->r, 0xFF);
		float dx = cosf(r->rot) * r->r * 0.75f, dy = sinf(r->rot) * r->r * 0.75f;
		scope_line(dl, r->x - dx, r->y - dy, r->x + dx, r->y + dy);
	}
	for (int i = 0; i < g.nfx; i++) {
		const struct fx *f = &g.fx[i];
		float k = f->t / f->life;
		uint8_t mask = 0;
		for (int j = 0; j < 8; j++) {   /* the ring breaks up */
			if (scope_randf() > k) {
				mask |= (uint8_t)(1u << j);
			}
		}
		scope_circle(dl, f->x, f->y, f->r * (0.3f + 1.6f * k), mask);
		for (int j = 0; j < f->n; j++) {
			float a = f->a + (float)j / (float)f->n * SCOPE_TAU, r0 = f->r * (0.5f + 2.2f * k), r1 = r0 + 0.03f;
			scope_line(dl, f->x + cosf(a) * r0, f->y + sinf(a) * r0, f->x + cosf(a) * r1, f->y + sinf(a) * r1);
		}
	}
	char s[16];
	snprintf(s, sizeof s, "%05d", g.score);
	scope_text(dl, s, 0.0f, 0.9f, 0.1f);
	if (g.state == ATTRACT) {
		scope_text(dl, "CORE GUARD", 0.0f, 0.66f, 0.12f);
		if ((int)floorf(g.t * 1.5f) % 2 == 0) {
			scope_text(dl, "PRESS FIRE", 0.0f, -0.68f, 0.09f);
		}
	} else if (g.state == OVER) {
		scope_text(dl, "GAME OVER", 0.0f, -0.62f, 0.13f);
	}
}
