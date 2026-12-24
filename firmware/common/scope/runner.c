/*
 * BEAM RUNNER: a jump and run over the ASCII-map levels in runner_levels.c.
 * Run, jump (hold for higher), stomp the sparks, grab the rings, reach the
 * spinning exit; a boss guards the last one. See game.h.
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

/* Per level (the state is about 6 KB). A bigger level loses what doesn't fit:
 * tools/runner_test.c (make check) tells. */
#define MAX_RINGS 64
#define MAX_ENEMIES 16
#define MAX_SPRINGS 8
#define MAX_CHECKS 8
#define MAX_SPIKES 64
#define MAX_FX 16
#define MAX_EDGES 160
#define MAX_CRUMBS 48
#define MAX_LIFTS 8
#define MAX_GATES 8
#define MAX_HEARTS 4
#define MAX_SHOCKS 6

#define LIFT_W 0.13f        /* half a lift's width */
#define CRUMB_HOLD 0.45f    /* a crumbling tile holds that long, then it is gone until CRUMB_BACK */
#define CRUMB_BACK 3.5f
#define GATE_PERIOD 2.6f    /* a gate: on, off, then sparks before it is on again */
#define GATE_ON 1.1f
#define GATE_WARN 2.1f
#define BOSS_R 0.17f
#define BOSS_HP 3
#define BOSS_RANGE (8.0f * TILE)
#define RINGS_A_LIFE 100

enum state { ATTRACT, PLAY, DEAD, OVER, CLEAR };
/* A walker walks, a hopper leaps after the runner, a moth flies a sine; an urchin walks and can't be stomped */
enum kind { WALKER, HOPPER, MOTH, URCHIN };

struct ring { float x, y, ph; bool got; };
struct enemy { float x, y, vx, rot; bool alive; uint8_t kind; float x0, y0, vy, t; };
struct crumb { int c, r; float t; };                          /* t: since it was stepped on, 0: whole */
struct lift { float x0, y0, x, y, px, py, ph; bool vert; };   /* y: its top; px, py: a frame ago */
struct gate { float x, y0, y1, ph; };
struct heart { float x, y; bool got; };
struct shock { float x, vx, t; };                             /* the boss' landing, running along the ground */
struct boss { float x, y, x0, y0, vx, vy, t, inv; int hp; bool awake; };
struct spring { float x, y, t; };
struct check { float x, y; bool on; };
struct spike { int c, r; };
struct fx { float x, y, r, t, life, a; int n; };
struct edge { float x0, y0, x1, y1; };

struct player {
	float x, y, vx, vy, squash, coyote, buf, walk;
	int face, ride;   /* ride: the lift it stands on, or -1 */
	bool on_ground, jumping;
};

static struct {
	enum state state, prev_state;
	bool attract, jump_prev, fire_prev;
	int score, lives, rings, li, ai_frames, lap, tries;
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
	struct crumb crumb[MAX_CRUMBS];
	struct lift lift[MAX_LIFTS];
	struct gate gate[MAX_GATES];
	struct heart heart[MAX_HEARTS];
	struct shock shock[MAX_SHOCKS];
	struct boss boss;   /* hp 0: none, or beaten */
	int ncrumb, nlift, ngate, nheart, nshock;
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

static struct crumb *crumb_at(int c, int r)
{
	for (int i = 0; i < g.ncrumb; i++) {
		if (g.crumb[i].c == c && g.crumb[i].r == r) {
			return &g.crumb[i];
		}
	}
	return NULL;
}

/* Outside the level left and right is a wall */
static bool solid(int c, int r)
{
	if (c < 0 || c >= g.W) {
		return true;
	}
	char ch = tile(c, r);
	if (ch == '-') {
		const struct crumb *k = crumb_at(c, r);
		return k && k->t < CRUMB_HOLD;
	}
	return ch == '=';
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
	g.p = (struct player){ .x = g.spawn_x, .y = g.spawn_y + 0.001f, .face = 1, .ride = -1 };
	g.cam = clamp_cam(g.p.x);
	for (int i = 0; i < g.ncrumb; i++) {
		g.crumb[i].t = 0.0f;
	}
	/* The boss goes back to sleep, but remembers its bruises */
	g.boss = (struct boss){ .x = g.boss.x0, .y = g.boss.y0, .x0 = g.boss.x0, .y0 = g.boss.y0, .hp = g.boss.hp };
	g.nshock = 0;
}

static void move_lifts(void)
{
	for (int i = 0; i < g.nlift; i++) {
		struct lift *l = &g.lift[i];
		float s = sinf(g.level_t * 1.5f + l->ph);
		l->px = l->x;
		l->py = l->y;
		l->x = l->x0 + (l->vert ? 0.0f : 3.0f * TILE * s);
		l->y = l->y0 + (l->vert ? 2.0f * TILE * s : 0.0f);
	}
}

/* How far up a gate at c, r reaches: to the next solid tile, at most 5 tiles */
static float gate_top(int c, int r)
{
	int k = 1;
	while (k < 5 && r - k >= 0 && tile(c, r - k) != '=') {
		k++;
	}
	return row_y(r - k);
}

static float gate_phase(const struct gate *z) { return fmodf(g.level_t + z->ph, GATE_PERIOD); }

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
	g.ncrumb = g.nlift = g.ngate = g.nheart = 0;
	g.boss = (struct boss){ 0 };
	g.tries = 0;
	g.level_t = g.clear_t = 0.0f;
	g.has_goal = false;
	for (int r = 0; r < R; r++) {
		for (int c = 0; c < g.W; c++) {
			char ch = tile(c, r);
			float x = ((float)c + 0.5f) * TILE, y = row_y(r);
			if (ch == 'o' && g.nring < MAX_RINGS) {
				g.ring[g.nring++] = (struct ring){ x, y + TILE / 2.0f, (float)c * 0.7f, false };
			} else if ((ch == 'E' || ch == 'H' || ch == 'W' || ch == 'U') && g.nenemy < MAX_ENEMIES) {
				uint8_t kind = ch == 'E' ? WALKER : ch == 'H' ? HOPPER : ch == 'W' ? MOTH : URCHIN;
				g.enemy[g.nenemy++] = (struct enemy){ .x = x, .y = y, .vx = kind == URCHIN ? -0.2f : -0.3f, .alive = true,
								      .kind = kind, .x0 = x, .y0 = y, .t = (float)(c % 5) * 0.2f };
			} else if (ch == '-' && g.ncrumb < MAX_CRUMBS) {
				g.crumb[g.ncrumb++] = (struct crumb){ c, r, 0.0f };
			} else if ((ch == 'M' || ch == 'N') && g.nlift < MAX_LIFTS) {
				g.lift[g.nlift++] = (struct lift){ .x0 = x, .y0 = y + TILE, .vert = ch == 'N', .ph = (float)c * 0.7f };
			} else if (ch == 'Z' && g.ngate < MAX_GATES) {
				g.gate[g.ngate++] = (struct gate){ x, y, gate_top(c, r), (float)c * 0.37f };
			} else if (ch == 'L' && g.nheart < MAX_HEARTS) {
				g.heart[g.nheart++] = (struct heart){ x, y + TILE / 2.0f, false };
			} else if (ch == 'X') {
				g.boss.x0 = x;
				g.boss.y0 = y;
				g.boss.hp = BOSS_HP;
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
	move_lifts();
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
	g.lap = 0;
	load(0);
}

int runner_state(void) { return (int)g.state; }
int runner_level(void) { return g.li; }
int runner_tune(void) { return runner_levels[g.li].tune; }

static bool floor_below(float x, float y)   /* ground up to 3 tiles down */
{
	for (int k = 0; k < 4; k++) {
		if (solid_at(x, y - 0.05f - (float)k * TILE)) {
			return true;
		}
	}
	return false;
}

/* Attract mode, in levels with lifts and gates: wait for them */
static void ai_wait(bool *want, bool *go)
{
	const struct player *p = &g.p;
	for (int i = 0; i < g.ngate; i++) {
		float d = g.gate[i].x - p->x, ph = gate_phase(&g.gate[i]);
		if (d > 0.05f && d < 0.2f && p->on_ground && p->y < g.gate[i].y1 && (ph < GATE_ON || ph > GATE_WARN - 0.3f)) {
			*want = *go = false;
		}
	}
	/* The lift to take: the first one ahead that it isn't on */
	const struct lift *l = NULL;
	for (int i = 0; i < g.nlift; i++) {
		const struct lift *k = &g.lift[i];
		if (i != p->ride && k->x0 > p->x - 0.1f && k->x0 - p->x < 1.1f && (!l || k->x0 < l->x0)) {
			l = k;
		}
	}
	if (!p->on_ground) {   /* over a pit: down onto the lift */
		if (l && !floor_below(p->x, p->y) && p->x > l->x) {
			*go = false;
		}
		return;
	}
	if (p->ride < 0 && floor_below(p->x + 0.1f, p->y)) {
		return;
	}
	bool land = false;   /* ground within a jump */
	for (float d = 0.3f; d < 0.7f; d += TILE / 2.0f) {
		land = land || (floor_below(p->x + d, p->y + 2.0f * TILE) && floor_below(p->x + d + 0.1f, p->y + 2.0f * TILE));
	}
	/* Where the lift will be when a jump comes down, 0.75 s on */
	float s = l ? sinf((g.level_t + 0.75f) * 1.5f + l->ph) : 0.0f;
	float d = l ? l->x0 + (l->vert ? 0.0f : 3.0f * TILE * s) - p->x : 9.0f, up = l ? l->y0 + (l->vert ? 2.0f * TILE * s : 0.0f) - p->y : 0.0f;
	*want = land || (d > 0.2f && d < 0.7f && up < 0.25f);
	*go = *want;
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
	bool go = true;
	if (g.nlift || g.ngate) {
		ai_wait(&want, &go);
	}
	/* Counted in frames, whatever their length: jump held for 21 frames, the next jump
	 * 25 frames after the last at the earliest (as tuned in the simulator) */
	if (want && p->on_ground && g.ai_frames >= 25) {
		g.ai_frames = 0;
	}
	if (g.ai_frames < 1000) {
		g.ai_frames++;
	}
	return (struct scope_input){ false, go, g.ai_frames <= 21 };
}

static void burst(float x, float y, float r, float life, float a, int n)
{
	if (g.nfx < MAX_FX) {
		g.fx[g.nfx++] = (struct fx){ x, y, r, 0.0f, life, a, n };
	}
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
	burst(g.p.x, g.p.y + 0.05f, 0.06f, 0.8f, 0.0f, 6);
}

/* A life, for a heart or a hundred rings */
static void one_up(void)
{
	g.lives += g.lives < 9;
	ev(SCOPE_SFX_LIFE);
}

/* The enemies that don't just walk; the walkers' way of turning is in runner_update */
static void leap(struct enemy *e, float dt)
{
	e->t += dt;
	if (e->kind == MOTH) {
		float x = e->x0 + 3.5f * TILE * sinf(e->t * 0.9f);
		e->vx = x - e->x;
		e->x = x;
		e->y = e->y0 + 0.1f * sinf(e->t * 3.1f);
		return;
	}
	if (e->y <= e->y0 && e->vy <= 0.0f) {   /* a hopper on the ground: a pause, then after the runner */
		e->vx = signf(g.p.x - e->x) * 0.4f;
		if (e->t > 0.8f) {
			e->vy = 1.5f;
		}
		return;
	}
	e->vy -= GRAV * dt;
	e->y += e->vy * dt;
	float nx = e->x + e->vx * dt, front = nx + signf(e->vx) * 0.05f;
	if (!solid_at(front, e->y0 + 0.04f) && solid_at(front, e->y0 - 0.02f)) {
		e->x = nx;
	}
	if (e->y <= e->y0) {
		e->y = e->y0;
		e->vy = 0.0f;
		e->t = 0.0f;
	}
}

static void boss_update(float dt)
{
	struct boss *b = &g.boss;
	const struct player *p = &g.p;
	for (int i = 0; i < g.nshock;) {
		struct shock *s = &g.shock[i];
		s->x += s->vx * dt;
		s->t += dt;
		if (s->t > 1.6f || solid_at(s->x, b->y0 + 0.04f) || !solid_at(s->x, b->y0 - 0.02f)) {
			*s = g.shock[--g.nshock];
		} else {
			i++;
		}
	}
	if (b->hp <= 0) {
		return;
	}
	b->inv = fmaxf(0.0f, b->inv - dt);
	if (!b->awake) {
		b->awake = fabsf(p->x - b->x) < 1.0f;
		b->t = 0.8f;
	} else if (b->y <= b->y0 && b->vy <= 0.0f) {
		if ((b->t -= dt) <= 0.0f) {
			b->vy = 1.9f;
			b->vx = clampf((p->x - b->x) / 0.85f, -0.6f, 0.6f);
		}
	} else {
		b->vy -= GRAV * dt;
		b->y += b->vy * dt;
		b->x = clampf(b->x + b->vx * dt, b->x0 - BOSS_RANGE, b->x0 + BOSS_RANGE);
		if (b->y <= b->y0) {   /* down: the ground shakes, both ways */
			b->y = b->y0;
			b->vy = 0.0f;
			b->t = 0.35f + 0.25f * (float)b->hp;
			for (int k = -1; k <= 1 && g.nshock < MAX_SHOCKS; k += 2) {
				g.shock[g.nshock++] = (struct shock){ b->x + (float)k * BOSS_R, (float)k * 0.75f, 0.0f };
			}
			ev(SCOPE_SFX_CRUMBLE);
		}
	}
}

/* What the later levels add to touch. True: it killed the runner */
static bool touch_more(void)
{
	struct player *p = &g.p;
	if (p->on_ground && p->ride < 0) {
		int r = row_of(p->y - 0.01f);
		for (int c = (int)floorf((p->x - PW / 2.0f) / TILE); c <= (int)floorf((p->x + PW / 2.0f) / TILE); c++) {
			struct crumb *k = tile(c, r) == '-' ? crumb_at(c, r) : NULL;
			if (k && k->t <= 0.0f) {
				k->t = 0.001f;
				ev(SCOPE_SFX_CRUMBLE);
			}
		}
	}
	for (int i = 0; i < g.nheart; i++) {
		struct heart *h = &g.heart[i];
		if (!h->got && fabsf(p->x - h->x) < 0.09f && fabsf(p->y + 0.05f - h->y) < 0.1f) {
			h->got = true;
			one_up();
		}
	}
	for (int i = 0; i < g.ngate; i++) {
		const struct gate *z = &g.gate[i];
		if (gate_phase(z) < GATE_ON && fabsf(p->x - z->x) < 0.02f + PW / 2.0f && p->y < z->y1 && p->y + PH > z->y0) {
			return true;
		}
	}
	struct boss *b = &g.boss;
	for (int i = 0; i < g.nshock; i++) {
		if (fabsf(p->x - g.shock[i].x) < 0.05f && p->y < b->y0 + 0.05f) {
			return true;
		}
	}
	if (b->hp > 0 && b->inv <= 0.0f && p->y < b->y + 2.0f * BOSS_R && p->y + PH > b->y && fabsf(p->x - b->x) < BOSS_R + 0.01f) {
		if (p->vy < 0.0f && p->y > b->y + 1.1f * BOSS_R) {
			p->vy = 1.9f;
			p->jumping = false;
			b->inv = 1.4f;
			g.score += 500;
			burst(b->x, b->y + BOSS_R, 0.1f, 0.6f, 0.0f, 8);
			if (--b->hp == 0) {
				g.score += 2000;
				g.nshock = 0;
				burst(b->x, b->y + BOSS_R, 0.2f, 1.4f, 0.3f, 12);
				ev(SCOPE_SFX_BIGBOOM);
			} else {
				ev(SCOPE_SFX_BOSS);
			}
			return false;
		}
		float dx = p->x - b->x, dy = p->y + PH / 2.0f - (b->y + BOSS_R);
		return dx * dx + dy * dy < (BOSS_R + 0.03f) * (BOSS_R + 0.03f);
	}
	return false;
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
	move_lifts();
	for (int i = 0; i < g.ncrumb; i++) {
		struct crumb *k = &g.crumb[i];
		if (k->t > 0.0f && (k->t += dt) > CRUMB_BACK) {
			/* Whole again, unless the runner is just there */
			float x = ((float)k->c + 0.5f) * TILE - g.p.x, y = row_y(k->r) - g.p.y;
			k->t = fabsf(x) < TILE && y > -TILE - 0.02f && y < PH + 0.02f ? CRUMB_BACK : 0.0f;
		}
	}
	/* Each time through all levels the enemies get faster */
	const float edt = dt * (1.0f + 0.25f * (float)(g.lap < 2 ? g.lap : 2));
	for (int i = 0; i < g.nenemy; i++) {
		struct enemy *e = &g.enemy[i];
		if (!e->alive) {
			continue;
		}
		e->rot += dt * 4.0f;
		if (e->kind == HOPPER || e->kind == MOTH) {
			leap(e, edt);
			continue;
		}
		float nx = e->x + e->vx * edt, front = nx + signf(e->vx) * 0.05f;
		if (solid_at(front, e->y + 0.04f) || !solid_at(front, e->y - 0.02f)) {
			e->vx = -e->vx;   /* a wall or an edge: turn */
		} else {
			e->x = nx;
		}
	}
	if (g.state == ATTRACT && g.level_t > 50.0f) {   /* stuck: show the next one */
		load(g.li + 1);
		return;
	}
	if (g.state == OVER) {
		g.over_t += dt;
		if (g.over_t > 1.5f && edge) {   /* on from the level it reached, the score from 0 */
			int li = g.li, lap = g.lap;
			runner_reset(false);
			if (li) {
				load(li);
			}
			g.lap = lap;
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
				if (++g.tries < 3) {
					respawn();
				} else {   /* too hard for it: show the next level */
					load(g.li + 1);
				}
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
		bool last = g.li == runner_level_count - 1;
		if ((g.clear_t += dt) > (last ? 6.0f : 2.5f)) {
			enum state st = g.attract ? ATTRACT : PLAY;
			g.lap += last;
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
	if (p->ride >= 0) {   /* the lift carries it, but not into a wall */
		const struct lift *l = &g.lift[p->ride];
		if (!box_hits(p->x + l->x - l->px, l->y + 0.001f, false)) {
			p->x += l->x - l->px;
			p->y = l->y;
		}
	}
	p->ride = -1;
	const int steps = 2;
	const float y_was = p->y;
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
	for (int i = 0; i < g.nlift && !p->on_ground && p->vy <= 0.0f; i++) {   /* lifts: solid from above only */
		const struct lift *l = &g.lift[i];
		if (fabsf(p->x - l->x) < LIFT_W + PW / 2.0f && p->y <= l->y && y_was >= fminf(l->y, l->py) - 0.012f) {
			p->squash = p->vy < -1.2f ? 0.12f : p->squash;
			p->y = l->y;
			p->vy = 0.0f;
			p->on_ground = true;
			p->ride = i;
		}
	}
	p->squash = fmaxf(0.0f, p->squash - dt);
	if (p->on_ground && fabsf(p->vx) > 0.1f) {
		p->walk += dt * fabsf(p->vx) * 22.0f;
	}
	/* Things to touch */
	boss_update(edt);
	if (box_hits(p->x, p->y, true) || touch_more()) {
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
			if (g.rings % RINGS_A_LIFE == 0) {
				one_up();
			}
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
		if (e->kind != URCHIN && p->vy < 0.0f && p->y > e->y + 0.035f) {   /* from above: stomped */
			e->alive = false;
			p->vy = 1.3f;
			p->jumping = false;
			g.score += e->kind == WALKER ? 100 : 200;
			ev(SCOPE_SFX_STOMP);
			burst(e->x, e->y + 0.045f, 0.04f, 0.45f, e->rot, 4);
		} else {
			die();
			return;
		}
	}
	if (p->y < -0.25f) {
		die();
		return;
	}
	if (g.has_goal && g.boss.hp <= 0 && fabsf(p->x - g.goal_x) < 0.09f && fabsf(p->y + 0.05f - g.goal_y) < 0.14f) {
		g.state = CLEAR;
		g.clear_t = 0.0f;
		g.score += 500 + 50 * (60 - (int)floorf(g.level_t) > 0 ? 60 - (int)floorf(g.level_t) : 0);
		ev(SCOPE_SFX_CLEAR);
	}
	g.cam += (clamp_cam(p->x + (float)p->face * 0.25f) - g.cam) * fminf(1.0f, dt * 3.0f);
}

/* In the drawing: level to picture, and what is in it */
#define SX(x) ((x) - cam)
#define SY(y) ((y) + LEVEL_Y0)
#define VIS(x) ((x) > X0 && (x) < X1)

/* ---- The scenery: a faint layer far behind the level, passing more slowly ----
 *
 * A shape gets at least one orbit, so only long ones can be faint: strokes
 * from about 0.4 on and big circles, one orbit each. Shorter ones are left out
 * on some passes (thin), if the list is short enough for that. It has no ground
 * to hide behind, so it stands on it (-0.68). */
#define SCENERY_BRIGHT 0.25f
struct stroke { float x0, y0, x1, y1; };   /* picture units */
struct strip { const struct stroke *s; int n; float period, speed; };
#define STRIP(s, period, speed) { s, (int)(sizeof(s) / sizeof(s)[0]), period, speed }

static const struct stroke HILLS[] = {
	{ 0.0f, -0.5f, 0.7f, -0.2f }, { 0.7f, -0.2f, 1.3f, -0.55f }, { 1.3f, -0.55f, 1.9f, -0.32f }, { 1.9f, -0.32f, 2.6f, -0.5f },
};
static const struct stroke PEAKS_FAR[] = {
	{ 0.0f, -0.2f, 0.5f, 0.35f }, { 0.5f, 0.35f, 0.95f, -0.1f }, { 0.95f, -0.1f, 1.5f, 0.55f },
	{ 1.5f, 0.55f, 2.1f, -0.15f }, { 2.1f, -0.15f, 2.5f, 0.2f }, { 2.5f, 0.2f, 3.0f, -0.2f },
};
static const struct stroke PEAKS_NEAR[] = {
	{ 0.0f, -0.62f, 0.55f, -0.12f }, { 0.55f, -0.12f, 1.1f, -0.6f }, { 1.1f, -0.6f, 1.6f, -0.3f }, { 1.6f, -0.3f, 2.2f, -0.62f },
};
static const struct stroke CAVE[] = {
	{ 0.1f, 0.28f, 0.25f, -0.2f }, { 0.25f, -0.2f, 0.4f, 0.28f }, { 1.0f, 0.28f, 1.15f, -0.08f }, { 1.15f, -0.08f, 1.3f, 0.28f },
	{ 0.6f, -0.68f, 0.75f, -0.25f }, { 0.75f, -0.25f, 0.9f, -0.68f }, { 1.7f, -0.68f, 1.9f, -0.05f }, { 1.9f, -0.05f, 2.1f, -0.68f },
};
static const struct stroke BOAT[] = {
	{ 0.0f, -0.42f, 0.5f, -0.42f }, { 0.0f, -0.42f, 0.1f, -0.52f }, { 0.1f, -0.52f, 0.4f, -0.52f }, { 0.4f, -0.52f, 0.5f, -0.42f },
	{ 0.22f, -0.42f, 0.22f, 0.12f }, { 0.22f, 0.12f, 0.48f, -0.34f }, { 0.48f, -0.34f, 0.22f, -0.34f }, { 0.22f, 0.02f, 0.02f, -0.34f },
	{ 0.02f, -0.34f, 0.22f, -0.34f },
};
static const struct stroke CITY[] = {
	{ 0.0f, -0.45f, 0.0f, -0.05f }, { 0.0f, -0.05f, 0.4f, -0.05f }, { 0.4f, -0.05f, 0.4f, -0.4f }, { 0.4f, -0.4f, 0.8f, -0.4f },
	{ 0.8f, -0.4f, 0.8f, 0.25f }, { 0.8f, 0.25f, 1.15f, 0.25f }, { 1.15f, 0.25f, 1.15f, -0.3f }, { 1.15f, -0.3f, 1.7f, -0.3f },
	{ 1.7f, -0.3f, 1.7f, 0.05f }, { 1.7f, 0.05f, 1.95f, 0.4f }, { 1.95f, 0.4f, 2.2f, 0.05f }, { 2.2f, 0.05f, 2.2f, -0.45f },
	{ 2.2f, -0.45f, 3.2f, -0.45f },
};
static const struct stroke RUINS[] = {
	{ 0.2f, -0.68f, 0.2f, 0.12f }, { 0.36f, -0.68f, 0.36f, 0.12f }, { 0.08f, 0.12f, 0.48f, 0.12f },
	{ 0.9f, -0.68f, 0.9f, -0.2f }, { 1.06f, -0.68f, 1.06f, -0.05f }, { 0.9f, -0.2f, 1.06f, -0.05f },
	{ 1.6f, -0.68f, 1.6f, -0.1f }, { 2.3f, -0.68f, 2.3f, -0.1f },   /* an arch, its round in draw_scenery */
};
static const struct stroke PYLONS[] = {
	{ -0.07f, -0.68f, 0.0f, 0.62f }, { 0.07f, -0.68f, 0.0f, 0.62f }, { -0.18f, 0.5f, 0.18f, 0.5f },
	{ 0.18f, 0.5f, 0.55f, 0.38f }, { 0.55f, 0.38f, 0.95f, 0.38f }, { 0.95f, 0.38f, 1.32f, 0.5f },
};

/* A strip of strokes, over and over, cut at both sides of the picture */
static void draw_strip(struct scope_dl *dl, const struct strip *t, float cam, float half, float dy)
{
	float off = cam * t->speed;
	for (int k = (int)floorf((off - half) / t->period) - 1; (float)k * t->period - off < half + 0.2f; k++) {
		for (int i = 0; i < t->n; i++) {
			const struct stroke *q = &t->s[i];
			float ox = (float)k * t->period - off, x0 = q->x0 + ox, y0 = q->y0, x1 = q->x1 + ox, y1 = q->y1;
			if (fmaxf(x0, x1) <= -half || fminf(x0, x1) >= half) {
				continue;
			}
			if (x0 != x1) {
				float m = (y1 - y0) / (x1 - x0), a = clampf(x0, -half, half), b = clampf(x1, -half, half);
				y1 = y0 + m * (b - x0);
				y0 += m * (a - x0);
				x0 = a;
				x1 = b;
			}
			/* A shape's centre reaches ±1 at the outputs, no further */
			if (fabsf(x0 + x1) * 0.5f * (dl->gain_x > 0.0f ? dl->gain_x : 1.0f) < 0.98f) {
				scope_line(dl, x0, y0 + dy, x1, y1 + dy);
			}
		}
	}
}

static bool scenery = true;
void runner_scenery(bool on) { scenery = on; }

static void draw_scenery(struct scope_dl *dl, float cam, float half)
{
	static const struct strip hills = STRIP(HILLS, 2.6f, 0.25f), far = STRIP(PEAKS_FAR, 3.0f, 0.15f),
				  near = STRIP(PEAKS_NEAR, 2.2f, 0.35f), cave = STRIP(CAVE, 2.4f, 0.4f), boat = STRIP(BOAT, 3.1f, 0.2f),
				  city = STRIP(CITY, 3.2f, 0.3f), ruins = STRIP(RUINS, 2.8f, 0.35f), pylons = STRIP(PYLONS, 1.5f, 0.5f);
	const float bright = dl->bright;
	const int thin = dl->thin;
	dl->bright = SCENERY_BRIGHT * bright;
	dl->thin = 4;
	switch (runner_levels[g.li].scenery) {
	case RUNNER_SUNRISE: {   /* the further on, the higher it stands */
		float y = -0.4f + 0.75f * cam / ((float)g.W * TILE), x = 0.35f;
		scope_circle(dl, x, y, 0.2f, 0xFF);
		for (int k = 0; k < 8; k++) {
			float a = ((float)k + g.t * 0.15f) * SCOPE_TAU / 8.0f, dx = cosf(a), dy = sinf(a);
			if (y + dy * 0.62f > -0.68f) {
				scope_line(dl, x + dx * 0.27f, y + dy * 0.27f, x + dx * 0.62f, y + dy * 0.62f);
			}
		}
		draw_strip(dl, &hills, cam, half, 0.0f);
		break;
	}
	case RUNNER_PEAKS:
		draw_strip(dl, &far, cam, half, 0.0f);
		draw_strip(dl, &near, cam, half, 0.0f);
		break;
	case RUNNER_CAVE:
		draw_strip(dl, &cave, cam, half, 0.0f);
		break;
	case RUNNER_SEA:
		scope_circle(dl, 0.5f, 0.42f, 0.17f, 0xFF);
		scope_line(dl, -half, -0.5f, half, -0.5f);
		draw_strip(dl, &boat, cam, half, 0.02f * sinf(g.t * 1.3f));
		break;
	case RUNNER_CITY:
		draw_strip(dl, &city, cam, half, 0.0f);
		break;
	case RUNNER_RUINS:
		draw_strip(dl, &ruins, cam, half, 0.0f);
		for (int k = (int)floorf((cam * ruins.speed - half) / ruins.period) - 1; k < 8; k++) {
			float x = (float)k * ruins.period - cam * ruins.speed + 1.95f;
			if (fabsf(x) < half - 0.1f) {
				scope_ellipse(dl, x, -0.1f, 0.35f, 0.35f, 0x0F);
			}
		}
		break;
	case RUNNER_WIRES:
		draw_strip(dl, &pylons, cam, half, 0.0f);
		break;
	case RUNNER_RIPPLES: {   /* the noise, spreading from where the boss is */
		float x = g.has_goal && g.boss.hp > 0 ? clampf((g.boss.x0 - cam) * 0.4f, -0.8f, 0.8f) : 0.0f;
		for (int k = 0; g.boss.hp > 0 && k < 4; k++) {
			float u = ((float)k + g.t * 0.35f) / 4.0f;
			scope_circle(dl, x, -0.1f, 0.15f + 0.75f * (u - floorf(u)), 0xFF);
		}
		break;
	}
	default:
		break;
	}
	dl->bright = bright;
	dl->thin = thin;
}

/* The water in the sea level's pits, near and bright */
static void draw_water(struct scope_dl *dl, float cam, float X0, float X1)
{
	const float step = 1.5f * TILE;
	for (int k = (int)floorf(X0 / step); (float)k * step < X1; k++) {
		float a = (float)k * step, b = a + step;
		if (ground((int)floorf(a / TILE), R - 1) || ground((int)floorf((b - 0.001f) / TILE), R - 1)) {
			continue;
		}
		scope_line(dl, SX(a), SY(0.05f + 0.025f * sinf(a * 7.0f + g.t * 2.5f)), SX(b), SY(0.05f + 0.025f * sinf(b * 7.0f + g.t * 2.5f)));
	}
}

static void draw_boss(struct scope_dl *dl, float cam, float X0, float X1)
{
	const struct boss *b = &g.boss;
	for (int i = 0; i < g.nshock; i++) {
		if (VIS(g.shock[i].x)) {
			float x = SX(g.shock[i].x), y = SY(b->y0);
			scope_line(dl, x - 0.04f, y, x, y + 0.08f);
			scope_line(dl, x, y + 0.08f, x + 0.04f, y);
		}
	}
	if (b->hp <= 0 || !VIS(b->x) || (b->inv > 0.0f && (int)(b->inv * 12.0f) % 2)) {
		return;
	}
	/* Noise, closed to a ring */
	enum { N = 14 };
	float x = SX(b->x), y = SY(b->y) + BOSS_R, r0 = 0.0f, r[N];
	for (int k = 0; k < N; k++) {
		r[k] = BOSS_R * (b->awake ? 0.78f + 0.3f * scope_randf() : k % 2 ? 0.95f : 0.85f);
	}
	r0 = r[0];
	for (int k = 0; k < N; k++) {
		float a = (float)k * SCOPE_TAU / (float)N, c = (float)(k + 1) * SCOPE_TAU / (float)N, r1 = k + 1 < N ? r[k + 1] : r0;
		scope_line(dl, x + cosf(a) * r[k], y + sinf(a) * r[k], x + cosf(c) * r1, y + sinf(c) * r1);
	}
	float look = clampf((g.p.x - b->x) * 0.1f, -0.03f, 0.03f);
	for (int k = -1; k <= 1; k += 2) {
		float ex = x + look + (float)k * 0.055f;
		if (b->awake) {
			scope_circle(dl, ex, y + 0.02f, 0.022f, 0xFF);
			scope_line(dl, ex - (float)k * 0.03f, y + 0.045f, ex + (float)k * 0.03f, y + 0.075f);   /* angry */
		} else {
			scope_line(dl, ex - 0.025f, y + 0.02f, ex + 0.025f, y + 0.02f);
		}
	}
	scope_line(dl, x + look - 0.045f, y - 0.06f, x + look + 0.045f, y - 0.06f);
	for (int k = 0; k < b->hp; k++) {
		scope_circle(dl, x + ((float)k - (float)(b->hp - 1) / 2.0f) * 0.06f, y + BOSS_R + 0.07f, 0.016f, 0xFF);
	}
}

/* What the later levels have */
static void draw_more(struct scope_dl *dl, float cam, float X0, float X1)
{
	for (int i = 0; i < g.ncrumb; i++) {
		const struct crumb *k = &g.crumb[i];
		float x = (float)k->c * TILE, y = row_y(k->r) + TILE;
		if (!VIS(x + TILE / 2.0f)) {
			continue;
		}
		if (k->t >= CRUMB_HOLD) {
			float f = k->t - CRUMB_HOLD;
			y -= 0.5f * GRAV * f * f;
			if (y < -0.2f || f > 0.6f) {
				continue;
			}
		} else if (k->t > 0.0f) {
			x += 0.012f * (scope_randf() - 0.5f);
			y -= 0.012f * scope_randf();
		}
		scope_line(dl, SX(x + 0.006f), SY(y), SX(x + TILE - 0.006f), SY(y));
		scope_line(dl, SX(x + 0.006f), SY(y), SX(x + TILE * 0.4f), SY(y - TILE * 0.45f));
		scope_line(dl, SX(x + TILE * 0.4f), SY(y - TILE * 0.45f), SX(x + TILE - 0.006f), SY(y));
	}
	for (int i = 0; i < g.nlift; i++) {
		const struct lift *l = &g.lift[i];
		if (!VIS(l->x)) {
			continue;
		}
		float x = SX(l->x), y = SY(l->y), w = LIFT_W * 0.65f;
		scope_line(dl, x - LIFT_W, y, x + LIFT_W, y);
		scope_line(dl, x - LIFT_W, y, x - w, y - 0.045f);
		scope_line(dl, x - w, y - 0.045f, x + w, y - 0.045f);
		scope_line(dl, x + w, y - 0.045f, x + LIFT_W, y);
		scope_ellipse(dl, x, y - 0.07f, 0.03f + 0.02f * fabsf(sinf(g.t * 9.0f)), 0.012f, 0xFF);
	}
	for (int i = 0; i < g.ngate; i++) {
		const struct gate *z = &g.gate[i];
		if (!VIS(z->x)) {
			continue;
		}
		float x = SX(z->x), y0 = SY(z->y0) + 0.02f, y1 = SY(z->y1) - 0.02f, ph = gate_phase(z);
		scope_circle(dl, x, y0, 0.02f, 0xFF);
		scope_circle(dl, x, y1, 0.02f, 0xFF);
		int n = ph < GATE_ON ? 7 : ph > GATE_WARN ? 2 : 0;   /* the arc; before it, sparks from below */
		float px = x, h = (y1 - y0 - 0.04f) / 7.0f;
		for (int k = 0; k < n; k++) {
			float nx = k == 6 ? x : x + 0.07f * (scope_randf() - 0.5f), y = y0 + 0.02f + (float)k * h;
			scope_line(dl, px, y, nx, y + h);
			px = nx;
		}
	}
	for (int i = 0; i < g.nheart; i++) {
		const struct heart *h = &g.heart[i];
		if (h->got || !VIS(h->x)) {
			continue;
		}
		float x = SX(h->x), y = SY(h->y) + 0.008f * sinf(g.t * 4.0f), w = 0.05f;
		scope_circle(dl, x - w / 2.0f, y + 0.015f, w / 2.0f, 0x0F);   /* the top halves */
		scope_circle(dl, x + w / 2.0f, y + 0.015f, w / 2.0f, 0x0F);
		scope_line(dl, x - w, y + 0.015f, x, y - 0.045f);
		scope_line(dl, x, y - 0.045f, x + w, y + 0.015f);
	}
}

static void draw_enemy(struct scope_dl *dl, const struct enemy *e, float x, float y)
{
	float look = signf(e->vx) * 0.012f;
	if (e->kind == HOPPER) {   /* legs folded on the ground, stretched in the air */
		bool up = e->y > e->y0;
		float ry = up ? 0.036f : 0.026f, foot = y - 0.045f, knee = up ? 0.045f : 0.062f;
		scope_ellipse(dl, x, y, 0.036f, ry, 0xFF);
		for (int k = -1; k <= 1; k += 2) {
			float s = (float)k;
			scope_line(dl, x + s * 0.03f, y - 0.01f, x + s * knee, up ? y - 0.03f : y + 0.025f);
			scope_line(dl, x + s * knee, up ? y - 0.03f : y + 0.025f, x + s * 0.04f, up ? foot - 0.02f : foot);
		}
		scope_circle(dl, x + look, y + 0.008f, 0.008f, 0xFF);
	} else if (e->kind == MOTH) {
		float flap = 0.045f * sinf(e->t * 16.0f);
		scope_ellipse(dl, x, y, 0.014f, 0.034f, 0xFF);
		for (int k = -1; k <= 1; k += 2) {
			float s = (float)k;
			scope_line(dl, x + s * 0.014f, y + 0.012f, x + s * 0.075f, y + 0.02f + flap);
			scope_line(dl, x + s * 0.075f, y + 0.02f + flap, x + s * 0.055f, y - 0.025f + flap * 0.5f);
			scope_line(dl, x + s * 0.055f, y - 0.025f + flap * 0.5f, x + s * 0.014f, y - 0.01f);
		}
	} else {   /* an urchin: spines all round */
		const int n = 7;
		for (int k = 0; k < n; k++) {
			float a = SCOPE_TAU * ((float)k / (float)n) + 0.25f * sinf(e->rot), d = SCOPE_TAU / (float)n / 2.0f;
			float tx = x + cosf(a) * 0.066f, ty = y + sinf(a) * 0.066f;
			scope_line(dl, x + cosf(a - d) * 0.034f, y + sinf(a - d) * 0.034f, tx, ty);
			scope_line(dl, tx, ty, x + cosf(a + d) * 0.034f, y + sinf(a + d) * 0.034f);
		}
		scope_circle(dl, x + look, y + 0.004f, 0.01f, 0xFF);
	}
}

void runner_draw(struct scope_dl *dl)
{
	/* What is on screen: a strip ±1.15 wide on a scope; on the round tube as
	 * far as its edge, which then cuts the level round (scope_line) */
	const float half = dl->round_r > 1.15f ? dl->round_r : 1.15f;
	const float cam = g.cam, X0 = cam - half, X1 = cam + half;
	if (scenery) {
		draw_scenery(dl, cam, half);
	}
	if (runner_levels[g.li].scenery == RUNNER_SEA) {
		draw_water(dl, cam, X0, X1);
	}
	draw_more(dl, cam, X0, X1);
	draw_boss(dl, cam, X0, X1);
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
		int k = g.boss.hp > 0 ? 0 : (int)floorf(g.t * 12.0f) & 7;   /* it stands still while the boss guards it */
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
		if (e->kind != WALKER) {
			draw_enemy(dl, e, x, y);
			continue;
		}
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
		if (g.li && g.over_t > 1.5f) {
			snprintf(s, sizeof s, "JUMP: LEVEL %d AGAIN", g.li + 1);
			scope_text(dl, s, 0.0f, 0.22f, 0.07f);
		}
	} else if (g.state == CLEAR && g.li == runner_level_count - 1) {
		scope_text(dl, "SILENCE AT LAST", 0.0f, 0.45f, 0.11f);
		scope_text(dl, g.clear_t < 3.0f ? "YOU BEAT THE NOISE" : "ONCE MORE, FASTER", 0.0f, 0.27f, 0.075f);
	} else if (g.state == CLEAR) {
		scope_text(dl, "LEVEL CLEAR", 0.0f, 0.4f, 0.12f);
	} else if (g.level_t < 2.2f) {
		snprintf(s, sizeof s, "%d %s", g.li + 1, runner_levels[g.li].name);
		scope_text(dl, s, 0.0f, 0.45f, 0.09f);
	}
}
