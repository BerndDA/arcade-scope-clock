/*
 * BEAM RUNNER: a jump and run over the ASCII-map levels in runner_levels.c.
 * Run, jump (hold for higher), stomp the sparks, grab the rings, reach the
 * spinning exit. See game.h.
 */
#include "game.h"
#include "runner_levels.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define TILE 0.12f
#define RUN_V 1.0f
#define GRAV 4.5f
#define JUMP_V 1.95f
#define SPRING_V 2.9f
#define PW 0.07f
#define PH 0.1f
#define LEVEL_Y0 -0.92f

/* Per level. The two levels need at most 47 edges, 20 rings and 5 enemies;
 * the state stays small for the ESP32 XY game (about 5 KB). A bigger level
 * loses what doesn't fit. */
#define MAX_RINGS 64
#define MAX_ENEMIES 16
#define MAX_SPRINGS 8
#define MAX_CHECKS 8
#define MAX_SPIKES 24
#define MAX_FX 16
#define MAX_EDGES 160

enum state { ATTRACT, PLAY, DEAD, OVER, CLEAR };

struct ring { float x, y, ph; bool got; };
struct enemy { float x, y, vx, rot; bool alive; };
struct spring { float x, y, t; };
struct check { float x, y; bool on; };
struct spike { int c, r; };
struct fx { float x, y, r, t, life, a; int n; };
struct edge { float x0, y0, x1, y1; };

struct player {
	float x, y, vx, vy, squash, coyote, buf, walk;
	int face;
	bool on_ground, jumping;
};

static struct {
	enum state state, prev_state;
	bool attract, jump_prev, fire_prev;
	int score, lives, rings, li, ai_frames;
	float t, level_t, clear_t, dead_t, over_t, cam;
	/* the level */
	const char *const *map;
	int len[RUNNER_ROWS], W;
	struct ring ring[MAX_RINGS];
	struct enemy enemy[MAX_ENEMIES];
	struct spring spring[MAX_SPRINGS];
	struct check check[MAX_CHECKS];
	struct spike spike[MAX_SPIKES];
	struct fx fx[MAX_FX];
	struct edge edge[MAX_EDGES];
	int nring, nenemy, nspring, ncheck, nspike, nfx, nedge;
	float start_x, start_y, spawn_x, spawn_y, goal_x, goal_y;
	bool has_goal;
	struct player p;
} g;

#define R RUNNER_ROWS

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float signf(float v) { return v > 0.0f ? 1.0f : v < 0.0f ? -1.0f : 0.0f; }

static float row_y(int r) { return (float)(R - 1 - r) * TILE; }
static int row_of(float y) { return R - 1 - (int)floorf(y / TILE); }

static char tile(int c, int r)
{
	if (c < 0 || c >= g.W || r < 0 || r >= R || c >= g.len[r]) {
		return ' ';
	}
	return g.map[r][c];
}

/* Outside the level left and right is a wall */
static bool solid(int c, int r)
{
	if (c < 0 || c >= g.W) {
		return true;
	}
	return tile(c, r) == '=';
}

static bool solid_at(float x, float y) { return solid((int)floorf(x / TILE), row_of(y)); }

/* Does the player's box at x, y touch solid ground (spikes: a spike's lower half)? */
static bool box_hits(float x, float y, bool spikes)
{
	int c0 = (int)floorf((x - PW / 2.0f) / TILE), c1 = (int)floorf((x + PW / 2.0f - 1e-6f) / TILE);
	int r0 = row_of(y + PH - 1e-6f), r1 = row_of(y);
	for (int r = r0; r <= r1; r++) {
		for (int c = c0; c <= c1; c++) {
			if (spikes ? tile(c, r) == '^' && y < row_y(r) + TILE * 0.5f : solid(c, r)) {
				return true;
			}
		}
	}
	return false;
}

static float clamp_cam(float x)
{
	float w = (float)g.W * TILE;
	return w <= 2.0f ? w / 2.0f : clampf(x, 1.0f, w - 1.0f);
}

static void ev(enum scope_sfx e)
{
	if (g.state != ATTRACT) {
		scope_sfx(e);
	}
}

static bool ground(int c, int r) { return c >= 0 && c < g.W && tile(c, r) == '='; }

static void add_edge(float x0, float y0, float x1, float y1)
{
	if (g.nedge < MAX_EDGES) {
		g.edge[g.nedge++] = (struct edge){ x0, y0, x1, y1 };
	}
}

/* Only the outline of solid ground: every exposed tile edge, merged into long lines */
static void build_edges(void)
{
	g.nedge = 0;
	for (int r = 0; r < R; r++) {
		for (int side = 0; side < 2; side++) {
			int dr = side ? 1 : -1;
			float y_off = side ? 0.0f : TILE;
			if (dr == 1 && r == R - 1) {
				continue;
			}
			int run = -1;
			for (int c = 0; c <= g.W; c++) {
				bool e = c < g.W && ground(c, r) && !ground(c, r + dr);
				if (e && run < 0) {
					run = c;
				}
				if (!e && run >= 0) {
					float y = row_y(r) + y_off;
					add_edge((float)run * TILE, y, (float)c * TILE, y);
					run = -1;
				}
			}
		}
	}
	for (int c = 0; c < g.W; c++) {
		for (int side = 0; side < 2; side++) {
			int dc = side ? 1 : -1;
			float x_off = side ? TILE : 0.0f;
			int run = -1;
			for (int r = 0; r <= R; r++) {
				bool e = r < R && ground(c, r) && !ground(c + dc, r);
				if (e && run < 0) {
					run = r;
				}
				if (!e && run >= 0) {
					float x = (float)c * TILE + x_off;
					add_edge(x, row_y(r - 1), x, row_y(run) + TILE);
					run = -1;
				}
			}
		}
	}
}

static void respawn(void)
{
	g.p = (struct player){ .x = g.spawn_x, .y = g.spawn_y + 0.001f, .face = 1 };
	g.cam = clamp_cam(g.p.x);
}

static void load(int i)
{
	g.li = i % runner_level_count;
	g.map = runner_levels[g.li].map;
	g.W = 0;
	for (int r = 0; r < R; r++) {
		int n = (int)strlen(g.map[r]);
		g.len[r] = n < RUNNER_MAX_W ? n : RUNNER_MAX_W;
		g.W = g.len[r] > g.W ? g.len[r] : g.W;
	}
	g.nring = g.nenemy = g.nspring = g.ncheck = g.nspike = g.nfx = 0;
	g.level_t = g.clear_t = 0.0f;
	g.has_goal = false;
	for (int r = 0; r < R; r++) {
		for (int c = 0; c < g.W; c++) {
			char ch = tile(c, r);
			float x = ((float)c + 0.5f) * TILE, y = row_y(r);
			if (ch == 'o' && g.nring < MAX_RINGS) {
				g.ring[g.nring++] = (struct ring){ x, y + TILE / 2.0f, (float)c * 0.7f, false };
			} else if (ch == 'E' && g.nenemy < MAX_ENEMIES) {
				g.enemy[g.nenemy++] = (struct enemy){ x, y, -0.3f, 0.0f, true };
			} else if (ch == 'S' && g.nspring < MAX_SPRINGS) {
				g.spring[g.nspring++] = (struct spring){ x, y, 0.0f };
			} else if (ch == 'C' && g.ncheck < MAX_CHECKS) {
				g.check[g.ncheck++] = (struct check){ x, y, false };
			} else if (ch == '^' && g.nspike < MAX_SPIKES) {
				g.spike[g.nspike++] = (struct spike){ c, r };
			} else if (ch == 'P') {
				g.start_x = x;
				g.start_y = y;
			} else if (ch == 'F') {
				g.goal_x = x;
				g.goal_y = y + 0.1f;
				g.has_goal = true;
			}
		}
	}
	g.spawn_x = g.start_x;
	g.spawn_y = g.start_y;
	build_edges();
	respawn();
}

void runner_reset(bool attract)
{
	/* fire_prev stays: a press that started the game is still held */
	g.attract = attract;
	g.state = attract ? ATTRACT : PLAY;
	g.score = 0;
	g.lives = 3;
	g.rings = 0;
	g.t = 0.0f;
	g.jump_prev = false;
	g.ai_frames = 25;
	load(0);
}

int runner_state(void) { return (int)g.state; }

static bool floor_below(float x, float y)   /* ground up to 3 tiles down */
{
	for (int k = 0; k < 4; k++) {
		if (solid_at(x, y - 0.05f - (float)k * TILE)) {
			return true;
		}
	}
	return false;
}

/* Attract mode: run right, jump over gaps, walls, spikes and sparks */
static struct scope_input ai(void)
{
	const struct player *p = &g.p;
	float ahead = p->x + 0.16f;
	bool want = !floor_below(ahead, p->y) && !floor_below(ahead + TILE, p->y);
	want = want || solid_at(p->x + 0.1f, p->y + 0.05f);
	for (int i = 0; !want && i < g.nspike; i++) {
		float sx = ((float)g.spike[i].c + 0.5f) * TILE - p->x;
		want = sx > 0.0f && sx < 0.25f && fabsf(row_y(g.spike[i].r) - p->y) < 0.1f;
	}
	for (int i = 0; !want && i < g.nenemy; i++) {
		const struct enemy *e = &g.enemy[i];
		want = e->alive && e->x - p->x > 0.0f && e->x - p->x < 0.32f && fabsf(e->y - p->y) < 0.12f;
	}
	/* Counted in frames, whatever their length: jump held for 21 frames, the next jump
	 * 25 frames after the last at the earliest (as tuned in the simulator) */
	if (want && p->on_ground && g.ai_frames >= 25) {
		g.ai_frames = 0;
	}
	if (g.ai_frames < 1000) {
		g.ai_frames++;
	}
	return (struct scope_input){ false, true, g.ai_frames <= 21 };
}

static void die(void)
{
	if (g.state == DEAD) {
		return;
	}
	g.prev_state = g.state;
	g.state = DEAD;
	g.dead_t = 0.0f;
	ev(SCOPE_SFX_DIE);
	if (g.nfx < MAX_FX) {
		g.fx[g.nfx++] = (struct fx){ g.p.x, g.p.y + 0.05f, 0.06f, 0.0f, 0.8f, 0.0f, 6 };
	}
}

void runner_update(float dt, struct scope_input input)
{
	g.t += dt;
	g.level_t += dt;
	struct scope_input in = g.state == ATTRACT ? ai() : input;
	bool jump = in.fire, edge = jump && !g.jump_prev;
	g.jump_prev = jump;
	if (g.state == ATTRACT && input.fire && !g.fire_prev) {
		runner_reset(false);
		ev(SCOPE_SFX_START);
		g.fire_prev = true;
		return;
	}
	g.fire_prev = input.fire;
	int n = 0;
	for (int i = 0; i < g.nfx; i++) {
		g.fx[i].t += dt;
		if (g.fx[i].t < g.fx[i].life) {
			g.fx[n++] = g.fx[i];
		}
	}
	g.nfx = n;
	for (int i = 0; i < g.nspring; i++) {
		g.spring[i].t = fmaxf(0.0f, g.spring[i].t - dt);
	}
	for (int i = 0; i < g.nenemy; i++) {
		struct enemy *e = &g.enemy[i];
		if (!e->alive) {
			continue;
		}
		e->rot += dt * 4.0f;
		float nx = e->x + e->vx * dt, front = nx + signf(e->vx) * 0.05f;
		if (solid_at(front, e->y + 0.04f) || !solid_at(front, e->y - 0.02f)) {
			e->vx = -e->vx;   /* a wall or an edge: turn */
		} else {
			e->x = nx;
		}
	}
	if (g.state == OVER) {
		g.over_t += dt;
		if (g.over_t > 1.5f && edge) {
			runner_reset(false);
			ev(SCOPE_SFX_START);
		} else if (g.over_t > 8.0f) {
			runner_reset(true);
		}
		return;
	}
	if (g.state == DEAD) {
		if ((g.dead_t += dt) > 1.3f) {
			if (g.prev_state == ATTRACT) {
				g.state = ATTRACT;
				respawn();
			} else if (--g.lives <= 0) {
				g.state = OVER;
				g.over_t = 0.0f;
			} else {
				g.state = PLAY;
				respawn();
			}
		}
		return;
	}
	if (g.state == CLEAR) {
		if ((g.clear_t += dt) > 2.5f) {
			enum state st = g.attract ? ATTRACT : PLAY;
			load(g.li + 1);
			g.state = st;
		}
		return;
	}
	struct player *p = &g.p;
	/* Run and jump: acceleration, coyote time, jump buffer, short hops when jump is released */
	int ax = in.left && !in.right ? -1 : in.right && !in.left ? 1 : 0;
	if (ax) {
		p->face = ax;
	}
	p->vx += ((float)ax * RUN_V - p->vx) * fminf(1.0f, dt * (p->on_ground ? 12.0f : 5.0f));
	p->coyote = p->on_ground ? 0.09f : p->coyote - dt;
	p->buf = edge ? 0.12f : p->buf - dt;
	if (p->buf > 0.0f && p->coyote > 0.0f) {
		p->vy = JUMP_V;
		p->buf = 0.0f;
		p->coyote = 0.0f;
		p->on_ground = false;
		p->jumping = true;
		ev(SCOPE_SFX_JUMP);
	}
	if (p->vy <= 0.0f) {
		p->jumping = false;
	}
	p->vy -= GRAV * dt * (p->vy > 0.0f && p->jumping && !jump ? 2.5f : 1.0f);   /* released early: a short hop */
	p->vy = fmaxf(p->vy, -3.5f);
	const int steps = 2;
	p->on_ground = false;
	for (int k = 0; k < steps; k++) {
		p->x += p->vx * dt / (float)steps;
		if (box_hits(p->x, p->y, false)) {
			p->x = p->vx > 0.0f ? floorf((p->x + PW / 2.0f) / TILE) * TILE - PW / 2.0f - 1e-4f
					    : (floorf((p->x - PW / 2.0f) / TILE) + 1.0f) * TILE + PW / 2.0f + 1e-4f;
			p->vx = 0.0f;
		}
		float vy0 = p->vy;
		p->y += p->vy * dt / (float)steps;
		if (box_hits(p->x, p->y, false)) {
			if (p->vy < 0.0f) {
				p->y = (floorf(p->y / TILE) + 1.0f) * TILE;
				p->on_ground = true;
				if (vy0 < -1.2f) {
					p->squash = 0.12f;
				}
			} else {
				p->y = floorf((p->y + PH) / TILE) * TILE - PH - 1e-4f;
			}
			p->vy = 0.0f;
		}
	}
	if (!p->on_ground && p->vy <= 0.0f && box_hits(p->x, p->y - 0.003f, false)) {
		p->on_ground = true;
	}
	p->squash = fmaxf(0.0f, p->squash - dt);
	if (p->on_ground && fabsf(p->vx) > 0.1f) {
		p->walk += dt * fabsf(p->vx) * 22.0f;
	}
	/* Things to touch */
	if (box_hits(p->x, p->y, true)) {
		die();
		return;
	}
	for (int i = 0; i < g.nspring; i++) {
		struct spring *s = &g.spring[i];
		if (fabsf(p->x - s->x) < TILE * 0.5f + PW / 2.0f && p->y < s->y + TILE * 0.6f && p->y + PH > s->y && p->vy <= 0.0f) {
			p->vy = SPRING_V;
			p->on_ground = false;
			p->jumping = false;
			s->t = 0.25f;
			ev(SCOPE_SFX_SPRING);
		}
	}
	for (int i = 0; i < g.nring; i++) {
		struct ring *r = &g.ring[i];
		if (!r->got && fabsf(p->x - r->x) < 0.07f && fabsf(p->y + 0.05f - r->y) < 0.08f) {
			r->got = true;
			g.rings++;
			g.score += 10;
			ev(SCOPE_SFX_RING);
		}
	}
	for (int i = 0; i < g.ncheck; i++) {
		struct check *c = &g.check[i];
		if (!c->on && fabsf(p->x - c->x) < 0.08f && fabsf(p->y - c->y) < 0.15f) {
			c->on = true;
			g.spawn_x = c->x;
			g.spawn_y = c->y;
			ev(SCOPE_SFX_CHECK);
		}
	}
	for (int i = 0; i < g.nenemy; i++) {
		struct enemy *e = &g.enemy[i];
		if (!e->alive || fabsf(p->x - e->x) > 0.07f || p->y > e->y + 0.09f || p->y + PH < e->y) {
			continue;
		}
		if (p->vy < 0.0f && p->y > e->y + 0.035f) {   /* from above: stomped */
			e->alive = false;
			p->vy = 1.3f;
			p->jumping = false;
			g.score += 100;
			ev(SCOPE_SFX_STOMP);
			if (g.nfx < MAX_FX) {
				g.fx[g.nfx++] = (struct fx){ e->x, e->y + 0.045f, 0.04f, 0.0f, 0.45f, e->rot, 4 };
			}
		} else {
			die();
			return;
		}
	}
	if (p->y < -0.25f) {
		die();
		return;
	}
	if (g.has_goal && fabsf(p->x - g.goal_x) < 0.09f && fabsf(p->y + 0.05f - g.goal_y) < 0.14f) {
		g.state = CLEAR;
		g.clear_t = 0.0f;
		g.score += 500 + 50 * (60 - (int)floorf(g.level_t) > 0 ? 60 - (int)floorf(g.level_t) : 0);
		ev(SCOPE_SFX_CLEAR);
	}
	g.cam += (clamp_cam(p->x + (float)p->face * 0.25f) - g.cam) * fminf(1.0f, dt * 3.0f);
}

void runner_draw(struct scope_dl *dl)
{
	/* What is on screen: a strip ±1.15 wide on a scope; on the round tube as
	 * far as its edge, which then cuts the level round (scope_line) */
	const float half = dl->round_r > 1.15f ? dl->round_r : 1.15f;
	const float cam = g.cam, X0 = cam - half, X1 = cam + half;
#define SX(x) ((x) - cam)
#define SY(y) ((y) + LEVEL_Y0)
#define VIS(x) ((x) > X0 && (x) < X1)
	for (int i = 0; i < g.nedge; i++) {
		const struct edge *e = &g.edge[i];
		if (e->y0 == e->y1) {
			float a = fmaxf(e->x0, X0), b = fminf(e->x1, X1);
			if (b - a > 0.005f) {
				scope_line(dl, SX(a), SY(e->y0), SX(b), SY(e->y1));
			}
		} else if (VIS(e->x0)) {
			scope_line(dl, SX(e->x0), SY(fmaxf(e->y0, -0.1f)), SX(e->x1), SY(e->y1));
		}
	}
	for (int i = 0; i < g.nspike; i++) {
		float x = (float)g.spike[i].c * TILE;
		if (!VIS(x)) {
			continue;
		}
		float y = SY(row_y(g.spike[i].r));
		for (int k = 0; k < 2; k++) {
			float a = SX(x + (float)k * TILE / 2.0f);
			scope_line(dl, a, y, a + TILE / 4.0f, y + TILE * 0.45f);
			scope_line(dl, a + TILE / 4.0f, y + TILE * 0.45f, a + TILE / 2.0f, y);
		}
	}
	for (int i = 0; i < g.nspring; i++) {
		const struct spring *s = &g.spring[i];
		if (!VIS(s->x)) {
			continue;
		}
		float h = TILE * (s->t > 0.0f ? 0.3f : 0.55f), x = SX(s->x), y = SY(s->y), w = TILE * 0.35f;
		scope_line(dl, x - w, y, x + w, y);
		scope_line(dl, x - w, y + h, x + w, y + h);
		scope_line(dl, x - w * 0.6f, y, x + w * 0.6f, y + h / 2.0f);
		scope_line(dl, x + w * 0.6f, y + h / 2.0f, x - w * 0.6f, y + h);
	}
	for (int i = 0; i < g.nring; i++) {
		const struct ring *r = &g.ring[i];
		if (r->got || !VIS(r->x)) {
			continue;
		}
		/* Spinning: only the width changes */
		scope_ellipse(dl, SX(r->x), SY(r->y), 0.004f + 0.03f * fabsf(cosf(g.t * 3.0f + r->ph)), 0.03f, 0xFF);
	}
	for (int i = 0; i < g.ncheck; i++) {
		const struct check *c = &g.check[i];
		if (!VIS(c->x)) {
			continue;
		}
		float x = SX(c->x), y = SY(c->y), fy = c->on ? y + 0.18f : y + 0.06f;
		scope_line(dl, x, y, x, y + 0.2f);
		scope_line(dl, x, fy, x + 0.07f, fy - 0.025f);
		scope_line(dl, x + 0.07f, fy - 0.025f, x, fy - 0.05f);
	}
	if (g.has_goal && VIS(g.goal_x)) {
		float x = SX(g.goal_x), y = SY(g.goal_y);
		int k = (int)floorf(g.t * 12.0f) & 7;
		/* The lit half spins: octant blanking at work */
		scope_circle(dl, x, y, 0.1f, (uint8_t)((0x0Fu << k | 0x0Fu >> (8 - k)) & 255));
		scope_circle(dl, x, y, 0.05f + 0.01f * sinf(g.t * 6.0f), 0xFF);
	}
	for (int i = 0; i < g.nenemy; i++) {
		const struct enemy *e = &g.enemy[i];
		if (!e->alive || !VIS(e->x)) {
			continue;
		}
		float x = SX(e->x), y = SY(e->y) + 0.045f;
		scope_circle(dl, x, y, 0.035f, 0xFF);
		for (int k = 0; k < 4; k++) {
			float a = e->rot + (float)k * SCOPE_TAU / 4.0f;
			scope_line(dl, x + cosf(a) * 0.035f, y + sinf(a) * 0.035f, x + cosf(a) * 0.06f, y + sinf(a) * 0.06f);
		}
		scope_circle(dl, x + signf(e->vx) * 0.012f, y + 0.008f, 0.008f, 0xFF);
	}
	if (g.state != DEAD && g.state != OVER) {
		const struct player *p = &g.p;
		float x = SX(p->x), y = SY(p->y), rx = 0.045f, ry = 0.042f;
		if (p->squash > 0.0f) {
			rx = 0.056f;
			ry = 0.034f;
		} else if (!p->on_ground) {
			rx = 0.038f;
			ry = 0.05f;
		}
		float by = y + 0.025f + ry;
		scope_ellipse(dl, x, by, rx, ry, 0xFF);
		scope_circle(dl, x + (float)p->face * rx * 0.45f, by + ry * 0.3f, 0.01f, 0xFF);
		if (p->on_ground && fabsf(p->vx) > 0.1f) {
			float s = sinf(p->walk) * 0.025f;
			scope_line(dl, x, y + 0.028f, x + s, y);
			scope_line(dl, x, y + 0.028f, x - s, y);
		} else {
			scope_line(dl, x - 0.01f, y + 0.028f, x - 0.022f, y + 0.008f);
			scope_line(dl, x + 0.01f, y + 0.028f, x + 0.022f, y + 0.008f);
		}
	}
	for (int i = 0; i < g.nfx; i++) {
		const struct fx *f = &g.fx[i];
		float k = f->t / f->life, x = SX(f->x), y = SY(f->y);
		uint8_t mask = 0;
		for (int j = 0; j < 8; j++) {
			if (scope_randf() > k) {
				mask |= (uint8_t)(1u << j);
			}
		}
		scope_circle(dl, x, y, f->r * (0.4f + 1.8f * k), mask);
		for (int j = 0; j < f->n; j++) {
			float a = f->a + (float)j / (float)f->n * SCOPE_TAU, r0 = f->r * (0.6f + 2.4f * k);
			scope_line(dl, x + cosf(a) * r0, y + sinf(a) * r0, x + cosf(a) * (r0 + 0.03f), y + sinf(a) * (r0 + 0.03f));
		}
	}
#undef SX
#undef SY
#undef VIS
	/* HUD */
	char s[40];
	snprintf(s, sizeof s, "%06d", g.score);
	scope_text(dl, s, -0.5f, 0.88f, 0.07f);
	scope_circle(dl, 0.2f, 0.88f, 0.025f, 0xFF);
	snprintf(s, sizeof s, "%02d", g.rings);
	scope_text(dl, s, 0.32f, 0.88f, 0.07f);
	scope_ellipse(dl, 0.6f, 0.895f, 0.028f, 0.026f, 0xFF);
	scope_circle(dl, 0.612f, 0.9f, 0.006f, 0xFF);
	scope_line(dl, 0.595f, 0.869f, 0.585f, 0.852f);
	scope_line(dl, 0.605f, 0.869f, 0.615f, 0.852f);
	snprintf(s, sizeof s, "X%d", g.lives > 0 ? g.lives : 0);
	scope_text(dl, s, 0.72f, 0.88f, 0.07f);
	if (g.state == ATTRACT) {
		scope_text(dl, "BEAM RUNNER", 0.0f, 0.5f, 0.14f);
		if ((int)floorf(g.t * 1.5f) % 2 == 0) {
			scope_text(dl, "PRESS JUMP", 0.0f, 0.3f, 0.08f);
		}
	} else if (g.state == OVER) {
		scope_text(dl, "GAME OVER", 0.0f, 0.4f, 0.13f);
	} else if (g.state == CLEAR) {
		scope_text(dl, "LEVEL CLEAR", 0.0f, 0.4f, 0.12f);
	} else if (g.level_t < 2.2f) {
		snprintf(s, sizeof s, "%d %s", g.li + 1, runner_levels[g.li].name);
		scope_text(dl, s, 0.0f, 0.45f, 0.09f);
	}
}
