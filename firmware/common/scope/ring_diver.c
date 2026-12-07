/*
 * RING DIVER: a 3D tunnel flight. See game.h.
 *
 * Seen from inside, every tunnel ring is a plain circle: one orbit, with
 * perspective only changing its radius and centre. A gate is a ring with
 * octant blanking: the lit octants are wall, the dark ones the gap. The 8
 * lanes around the wall are the 8 octants.
 *
 * The random numbers are drawn in a fixed order (the simulator's check
 * compares this with the former JavaScript version on the same sequence).
 */
#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define F 0.85f          /* focal length: screen = F * world / depth */
#define NEAR 0.9f        /* visible depth range (tunnel radius 1) */
#define FAR 11.0f
#define PZ 1.1f          /* the ship's depth in front of the camera */
#define LANE_R 0.78f     /* the ship flies this far out from the tunnel axis */
#define REPEAT 0.14f     /* s between lane steps while a key is held */
#define OCT (SCOPE_TAU / 8.0f)

#define MAX_GATES 64
#define MAX_CUBES 64

enum state { ATTRACT, PLAY, DEAD, OVER };

/* Depths along the tunnel are double: after a long flight float would make the near rings jitter */
struct gate { double d; uint8_t mask; int g0, w; };
struct cube { double d; float a; int lane; bool got; };

static struct {
	enum state state;
	bool attract, fire_prev, has_crash;
	int lives, target, hold_dir, gap, passed, ngates, ncubes;
	double dist, next_gate;
	float score, t, v, p, hold_t, dead_t, over_t, curve, crash_x, crash_y;
	float ph7, ph11;   /* the bend's phases at dist: dist / 7 and dist / 11 + 1, reduced to 0 … 2π */
	struct gate gates[MAX_GATES];
	struct cube cubes[MAX_CUBES];
} g;

static const int8_t CUBE_V[8][3] = {
	{ -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 },
};
static const uint8_t CUBE_E[12][2] = {
	{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
};

static float rnd(float a, float b) { return a + scope_randf() * (b - a); }
static float round_half_up(float v) { return floorf(v + 0.5f); }
static float signf(float v) { return v > 0.0f ? 1.0f : v < 0.0f ? -1.0f : 0.0f; }

static void lane_dir(float p, float *x, float *y)   /* centre of octant p */
{
	float ph = (p + 0.5f) * OCT;
	*x = -cosf(ph);
	*y = sinf(ph);
}

static int lane8(float p) { return (((int)round_half_up(p) % 8) + 8) % 8; }
static int lane_delta(int to, int from) { return (((to - from) % 8) + 12) % 8 - 4; }   /* shortest way round, -4 … 3 */

/*
 * The tunnel's centre line is (curve * 2.4 sin(d/7), curve * 1.8 sin(d/11 + 1)); the camera
 * looks along its tangent (a difference over h = 0.01). The differences of sines are taken as
 * sin(b + s) - sin(b) = 2 cos(b + s/2) sin(s/2): the same values without the cancellation.
 */
static float dsin(float b, float s) { return 2.0f * cosf(b + s / 2.0f) * sinf(s / 2.0f); }

static void set_phases(void)
{
	g.ph7 = (float)fmod(g.dist / 7.0, (double)SCOPE_TAU);
	g.ph11 = (float)fmod(g.dist / 11.0 + 1.0, (double)SCOPE_TAU);
}

/* World point at depth z in front of the camera to the screen */
static void project(float x, float y, float z, float *sx, float *sy)
{
	const float h = 0.01f, a = g.curve;
	float ox = a * 2.4f * (dsin(g.ph7, z / 7.0f) - z * dsin(g.ph7, h / 7.0f) / h);
	float oy = a * 1.8f * (dsin(g.ph11, z / 11.0f) - z * dsin(g.ph11, h / 11.0f) / h);
	*sx = F * (x + ox) / z;
	*sy = F * (y + oy) / z;
}

void ring_diver_reset(bool attract)
{
	g.attract = attract;
	g.state = attract ? ATTRACT : PLAY;
	g.score = 0.0f;
	g.lives = 3;
	g.t = 0.0f;
	g.dist = 0.0;
	g.v = 4.0f;
	g.p = 5.0f;
	g.target = 5;
	g.hold_t = 0.0f;
	g.hold_dir = 0;
	g.ngates = g.ncubes = 0;
	g.next_gate = 8.0;
	g.gap = 5;
	g.passed = 0;
	g.dead_t = 0.0f;
	g.over_t = 0.0f;
	g.fire_prev = false;
	g.curve = 0.0f;
	set_phases();
}

static void ev(enum scope_sfx e)
{
	if (g.state != ATTRACT) {
		scope_sfx(e);
	}
}

static int gap_width(void)
{
	if (g.passed < 8) {
		return 3;
	}
	if (g.passed < 20) {
		return 2;
	}
	return scope_randf() < 0.6f ? 1 : 2;
}

/* New gates near the far end, each gap reachable from the last one */
static void spawn(void)
{
	while (g.next_gate < g.dist + (double)FAR + 1.0) {
		int w = gap_width();
		g.gap = (g.gap + (int)round_half_up(rnd(-3.0f, 3.0f)) + 8) % 8;
		uint8_t mask = 0xFF;
		for (int k = 0; k < w; k++) {
			mask &= (uint8_t)~(1u << ((g.gap + k) % 8));
		}
		if (g.ngates < MAX_GATES) {
			g.gates[g.ngates++] = (struct gate){ g.next_gate, mask, g.gap, w };
		}
		/* A cube halfway to the next gate, in a lane between the two gaps */
		float spacing = g.v * fmaxf(0.8f, 1.4f - (float)g.passed * 0.015f);   /* seconds between gates */
		if (scope_randf() < 0.7f) {
			int lane = (g.gap + (int)round_half_up(rnd(-2.0f, 2.0f)) + 8) % 8;
			float a = rnd(0.0f, SCOPE_TAU);
			if (g.ncubes < MAX_CUBES) {
				g.cubes[g.ncubes++] = (struct cube){ g.next_gate + (double)(spacing / 2.0f), a, lane, false };
			}
		}
		g.next_gate += (double)spacing;
	}
}

/* Attract mode: steer for the nearest open lane of the next gate, else for the next cube */
static struct scope_input ai(void)
{
	struct scope_input in = { false, false, false };
	const struct gate *gt = 0;
	for (int i = 0; i < g.ngates && !gt; i++) {
		if ((float)(g.gates[i].d - g.dist) > PZ - 0.2f) {
			gt = &g.gates[i];
		}
	}
	int want = 0;
	if (gt && (float)(gt->d - g.dist) < 9.0f) {
		int best = 99;
		for (int k = 0; k < 8; k++) {
			if (!(gt->mask >> k & 1)) {
				int dk = lane_delta(k, g.target);
				if (abs(dk) < abs(best)) {
					best = dk;
				}
			}
		}
		want = best;
	} else {
		for (int i = 0; i < g.ncubes; i++) {
			if ((float)(g.cubes[i].d - g.dist) > PZ) {
				want = lane_delta(g.cubes[i].lane, g.target);
				break;
			}
		}
	}
	if (want > 0) {
		in.left = true;
	} else if (want < 0) {
		in.right = true;
	}
	return in;
}

static void ship_xy(float *x, float *y)
{
	lane_dir(g.p, x, y);
	*x *= LANE_R;
	*y *= LANE_R;
}

void ring_diver_update(float dt, struct scope_input input)
{
	g.t += dt;
	struct scope_input in = g.state == ATTRACT ? ai() : input;
	bool fire_edge = input.fire && !g.fire_prev;
	g.fire_prev = input.fire;
	if (g.state == ATTRACT && fire_edge) {
		ring_diver_reset(false);
		ev(SCOPE_SFX_START);
		return;
	}
	if (g.state == OVER) {   /* goes on with the frame either way */
		g.over_t += dt;
		if (g.over_t > 1.5f && fire_edge) {
			ring_diver_reset(false);
			ev(SCOPE_SFX_START);
		} else if (g.over_t > 8.0f) {
			ring_diver_reset(true);
		}
	}
	if (g.state == DEAD && (g.dead_t += dt) > 1.6f) {
		if (g.attract) {
			g.state = ATTRACT;
		} else if (--g.lives <= 0) {
			g.state = OVER;
			g.over_t = 0.0f;
		} else {
			g.state = PLAY;
		}
		/* A clear stretch to start again */
		int n = 0;
		for (int i = 0; i < g.ngates; i++) {
			if (g.gates[i].d - g.dist > 6.0) {
				g.gates[n++] = g.gates[i];
			}
		}
		g.ngates = n;
		n = 0;
		for (int i = 0; i < g.ncubes; i++) {
			if (g.cubes[i].d - g.dist > 6.0) {
				g.cubes[n++] = g.cubes[i];
			}
		}
		g.ncubes = n;
	}
	const bool flying = g.state == PLAY || g.state == ATTRACT;

	/* Steering: one lane per press, repeating while held. Right goes anticlockwise,
	 * so at the bottom of the tunnel it moves the ship to the right. */
	int dir = flying ? (in.left ? 1 : 0) - (in.right ? 1 : 0) : 0;
	if (dir != g.hold_dir) {
		g.hold_dir = dir;
		g.hold_t = 0.0f;
		g.target += dir;
	} else if (dir && (g.hold_t += dt) >= REPEAT) {
		g.hold_t -= REPEAT;
		g.target += dir;
	}
	float dp = (float)g.target - g.p;
	g.p += signf(dp) * fminf(fabsf(dp), dt * 14.0f);

	if (g.state == DEAD) {
		g.v *= powf(0.2f, dt);
	} else if (g.state != OVER) {
		g.v = fminf(9.0f, 4.0f + g.t * 0.05f + (float)g.passed * 0.04f);
	} else {
		g.v = 3.0f;
	}
	g.curve = fminf(1.0f, (float)(g.dist / 120.0));
	double before = g.dist;
	g.dist += (double)(g.v * dt);
	set_phases();
	if (g.state == PLAY) {
		g.score += g.v * dt;
	}
	spawn();

	/* Things that pass the ship's depth this frame */
	double at = g.dist + (double)PZ, was = before + (double)PZ;
	int lane = lane8(g.p);
	for (int i = 0; i < g.ngates; i++) {
		const struct gate *gt = &g.gates[i];
		if (!(gt->d > was && gt->d <= at) || !flying) {
			continue;
		}
		if (gt->mask >> lane & 1) {
			g.state = DEAD;
			g.dead_t = 0.0f;
			ev(SCOPE_SFX_BIGBOOM);
			float x, y;
			ship_xy(&x, &y);
			project(x, y, PZ, &g.crash_x, &g.crash_y);
			g.has_crash = true;
		} else {
			g.passed++;
			if (g.state == PLAY) {
				g.score += gt->w == 1 ? 30.0f : 10.0f;
			}
			if (g.passed % 10 == 0) {
				ev(SCOPE_SFX_WAVE);
			}
		}
	}
	for (int i = 0; i < g.ncubes; i++) {
		struct cube *c = &g.cubes[i];
		if (c->got || !(c->d > was && c->d <= at) || !flying) {
			continue;
		}
		if (c->lane == lane) {
			c->got = true;
			if (g.state == PLAY) {
				g.score += 50.0f;
			}
			ev(SCOPE_SFX_RING);
		}
	}
	int n = 0;
	for (int i = 0; i < g.ngates; i++) {
		if (g.gates[i].d - g.dist > (double)NEAR) {
			g.gates[n++] = g.gates[i];
		}
	}
	g.ngates = n;
	n = 0;
	for (int i = 0; i < g.ncubes; i++) {
		if (g.cubes[i].d - g.dist > (double)NEAR && !g.cubes[i].got) {
			g.cubes[n++] = g.cubes[i];
		}
	}
	g.ncubes = n;
}

void ring_diver_draw(struct scope_dl *dl)
{
	const double D = g.dist;
	float cx, cy;
	/* Plain rings, one per world unit */
	for (double d = ceil(D + (double)NEAR); d < D + (double)FAR; d += 1.0) {
		float z = (float)(d - D);
		project(0.0f, 0.0f, z, &cx, &cy);
		scope_circle(dl, cx, cy, F / z, 0xFF);
	}
	/* Gates: two arcs with the same mask make a thick wall, two short lines close the gap's edges */
	for (int i = 0; i < g.ngates; i++) {
		const struct gate *gt = &g.gates[i];
		float z = (float)(gt->d - D);
		if (z >= FAR || z <= NEAR) {
			continue;
		}
		project(0.0f, 0.0f, z, &cx, &cy);
		float r = F / z;
		dl->bright = 1.5f;
		scope_circle(dl, cx, cy, r, gt->mask);
		scope_circle(dl, cx, cy, r * 0.8f, gt->mask);
		dl->bright = 1.0f;
		for (int k = 0; k < 2; k++) {
			float ph = (float)(k ? gt->g0 + gt->w : gt->g0) * OCT, ux = -cosf(ph), uy = sinf(ph);
			scope_line(dl, cx + ux * r * 0.8f, cy + uy * r * 0.8f, cx + ux * r, cy + uy * r);
		}
	}
	/* Cubes: real 3D wireframes, spinning, in their lane */
	for (int i = 0; i < g.ncubes; i++) {
		const struct cube *c = &g.cubes[i];
		float z0 = (float)(c->d - D);
		if (z0 >= FAR - 1.0f || z0 <= NEAR + 0.2f) {
			continue;
		}
		float lx, ly, a = c->a + g.t * 2.2f, b = g.t * 1.3f, s = 0.14f, px[8], py[8];
		lane_dir((float)c->lane, &lx, &ly);
		float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
		for (int k = 0; k < 8; k++) {
			float x = CUBE_V[k][0], y = CUBE_V[k][1], zz = CUBE_V[k][2];
			float x1 = x * ca - zz * sa, z1 = x * sa + zz * ca;
			float y1 = y * cb - z1 * sb, z2 = y * sb + z1 * cb;
			project(lx * LANE_R + x1 * s, ly * LANE_R + y1 * s, z0 + z2 * s, &px[k], &py[k]);
		}
		for (int e = 0; e < 12; e++) {
			int p = CUBE_E[e][0], q = CUBE_E[e][1];
			scope_line(dl, px[p], py[p], px[q], py[q]);
		}
	}
	/* The ship, seen from behind: wings on the wall side, nose pointing down the tunnel */
	if (g.state != DEAD && g.state != OVER) {
		float ux, uy;
		lane_dir(g.p, &ux, &uy);
		float tx = -uy, ty = ux, R = LANE_R, wl[2], wr[2], nose[2], fin[2];
#define P(r, t, z, out) project(ux * (r) + tx * (t), uy * (r) + ty * (t), z, &out[0], &out[1])
		P(R + 0.02f, -0.17f, PZ, wl);
		P(R + 0.02f, 0.17f, PZ, wr);
		P(R - 0.08f, 0.0f, PZ + 0.55f, nose);
		P(R - 0.12f, 0.0f, PZ + 0.05f, fin);
#undef P
		scope_line(dl, wl[0], wl[1], nose[0], nose[1]);
		scope_line(dl, wr[0], wr[1], nose[0], nose[1]);
		scope_line(dl, wl[0], wl[1], wr[0], wr[1]);
		scope_line(dl, fin[0], fin[1], nose[0], nose[1]);
	} else if (g.state == DEAD && g.has_crash) {
		float k = g.dead_t / 1.6f;
		for (int i = 0; i < 3; i++) {
			scope_circle(dl, g.crash_x, g.crash_y, 0.03f + k * (0.12f + (float)i * 0.1f), i & 1 ? 0xAA : 0x55);
		}
	}
	/* HUD */
	char s[24];
	snprintf(s, sizeof s, "%06d", (int)floorf(g.score));
	scope_text(dl, s, 0.0f, 0.9f, 0.07f);
	if (g.state != ATTRACT) {
		snprintf(s, sizeof s, "X%d", g.lives > 0 ? g.lives : 0);
		scope_text(dl, s, 0.7f, 0.9f, 0.07f);
	}
	if (g.state == ATTRACT) {
		scope_text(dl, "RING DIVER", 0.0f, 0.42f, 0.14f);
		if ((int)floorf(g.t * 1.5f) % 2 == 0) {
			scope_text(dl, "PRESS FIRE", 0.0f, 0.24f, 0.08f);
		}
	} else if (g.state == OVER) {
		scope_text(dl, "GAME OVER", 0.0f, 0.35f, 0.13f);
	}
}
