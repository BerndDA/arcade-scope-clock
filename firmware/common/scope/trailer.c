/*
 * TRAILER: what a cinema plays to show off its sound, for one SID and one
 * loudspeaker. See game.h. First its splash, ORBY ATMOS 2Z: two dimensions
 * and Z, the blanking. In the dark a point of light falls, ripples spread,
 * it circles around us; the title unfolds from it, turned in space, and
 * swings in; then it swells in brightness alone. The film leader and the rating card; an orb
 * bounces in and becomes three voices, then a swarm that glides into a huge
 * chord and the logo. But one orb was flung out of the hall: the 0 of
 * "SURROUND 1.0" is missing, the chord runs down, the audience (a ring of
 * orbs that look at whatever happens) waits. Giana hops along the letters
 * and kicks it into its place: the full chord, and the sound blows her hair
 * into its punk shape.
 *
 * Everything is a function of the frame; the times are the sound's too
 * (../sound/trailer_cues.h), so picture and sound stay together. Laid out for
 * a scope's ±1 as well as the tube. Giana is the cartoon of VICE's
 * scopegame.c with legs of her own, so no data of the game is needed.
 */
#include "game.h"

#include <math.h>

#include "../sound/trailer_cues.h"

#define TUBE_ZOOM 1.2f        /* the round tube shows more than a scope's ±1 */
#define PI 3.14159265f
#define FPS 50.0f
#define HOLD 600              /* frames the last picture stands before trailer_done() */

#define SWARM 72               /* orbs in the swarm */
#define SWARM_EVERY 4.8f      /* frames from one to the next */
#define SEATS 30              /* the audience: orbs on a ring */
#define SEAT_R 0.93f
#define SEAT_SIZE 0.038f
#define COUGHER 11            /* the seat that coughs */
#define POPCORN 14

#define FLOOR_Y (-0.4f)       /* where the first orb bounces */
#define ORB 0.17f             /* its radius there */

/* The logo: ORBY, its letters LOGO_PITCH apart, and SURROUND 1.0 with the
 * orb as the 0 */
#define LOGO_S 0.17f          /* half the cap height */
#define LOGO_PITCH (1.5f * LOGO_S)
#define LOGO_Y 0.02f          /* baseline */
#define LOGO_TOP (LOGO_Y + 2.0f * LOGO_S)
#define SUB_S 0.072f
#define SUB_Y (-0.29f)
#define SUB_X (-0.63f)        /* its left edge */
#define GAP_X 0.585f
#define GAP_Y (SUB_Y + GAP_R)
#define GAP_R 0.078f
#define TAG_Y (-0.53f)

#define GIANA_S 0.0152f       /* one of her 24 pixels */

static float now;             /* in frames */
static bool held;

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static float mix(float a, float b, float k) { return a + (b - a) * k; }
static float since(int cue) { return now - (float)cue; }
static bool within(int a, int b) { return now >= (float)a && now < (float)b; }

/* Is x, y where the position DACs reach? They would hold a shape beyond at the edge */
static bool reach(const struct scope_dl *dl, float x, float y)
{
	return fabsf(x) * (dl->gain_x > 0.0f ? dl->gain_x : 1.0f) < 0.99f && fabsf(y) * (dl->gain_y > 0.0f ? dl->gain_y : 1.0f) < 0.99f;
}

/* 0..1, always the same for i, k: the orbs' own ways */
static float rnd(int i, int k)
{
	uint32_t h = (uint32_t)i * 374761393u + (uint32_t)k * 668265263u + 1274126177u;
	h = (h ^ h >> 13) * 1103515245u;
	return (float)((h ^ h >> 16) & 0xFFFF) / 65536.0f;
}

/* A spring let go at age 0: 1, then swinging to 0 */
static float spring(float age) { return age < 0.0f ? 0.0f : expf(-age / 7.0f) * cosf(age * 0.55f); }

void trailer_reset(void)
{
	now = 0.0f;
	held = true;   /* the button that chose it */
	scope_sfx(SCOPE_SFX_TRAILER);
}

void trailer_update(float dt, struct scope_input in)
{
	now += dt * FPS;
	if (in.fire && !held && now > FPS) {
		trailer_reset();
	}
	held = in.fire;
}

bool trailer_playing(void) { return now < TC_END; }
bool trailer_done(void) { return now > TC_END + HOLD; }

/* ---- The first orb, with a face ---- */

struct orb {
	float x, y, r;
	float squash;         /* > 0: flat and wide */
	float roll;           /* its eyes' angle */
	float lx, ly;         /* where it looks, -1..1 */
	float mouth;          /* < 0: a smile, else how far it is open */
	bool blink;
};

static void draw_orb(struct scope_dl *dl, const struct orb *o)
{
	float rx = o->r * (1.0f + o->squash), ry = o->r * (1.0f - o->squash), c = cosf(o->roll), s = sinf(o->roll);

	if (!reach(dl, o->x, o->y)) {
		return;
	}
	scope_ellipse(dl, o->x, o->y, rx, ry, 0xFF);
	for (int d = -1; d < 2; d += 2) {
		float u = 0.36f * (float)d, v = 0.2f;
		float x = o->x + rx * (u * c - v * s), y = o->y + ry * (u * s + v * c);

		if (o->blink) {
			scope_line(dl, x - 0.2f * rx, y, x + 0.2f * rx, y);
			continue;
		}
		scope_ellipse(dl, x, y, 0.24f * rx, 0.3f * ry, 0xFF);
		scope_circle(dl, x + 0.1f * rx * o->lx, y + 0.14f * ry * o->ly, 0.08f * o->r, 0xFF);
	}
	if (o->mouth < 0.0f) {
		if (c > 0.9f) {   /* an arc can't be turned: only when it is upright */
			scope_ellipse(dl, o->x, o->y - 0.18f * ry, 0.45f * rx, 0.4f * ry, 0xF0);
		}
	} else {
		scope_ellipse(dl, o->x + 0.42f * rx * s, o->y - 0.42f * ry * c, 0.16f * rx, (0.05f + 0.22f * o->mouth) * ry, 0xFF);
	}
}

/* ---- The splash: ORBY ATMOS 2Z ---- */

#define SPLASH_S 0.2f         /* half the cap height; the rows from edge to edge */
#define SPLASH_W 0.54f        /* the outer letters' middles */
#define SPLASH_ORBITS 560     /* its list is always that long, the rest dark; with the dark orbits before jumps a frame */

struct pose { float cy, sy, cr, sr, size, x, y; };

static void pose_map(const void *ctx, float *x, float *y)
{
	const struct pose *p = ctx;
	float u = *x * p->cr - *y * p->sr, v = *x * p->sr + *y * p->cr;   /* tilted, turned about the upright axis, seen from 2.2 away */
	float k = p->size / (1.0f + u * p->sy * p->size / 2.2f);

	*x = p->x + u * p->cy * k;
	*y = p->y + v * k;
}

/* n letters, the outer ones' middles at -w and w, on the baseline y; s: half
 * the cap height; bright: how often each stroke is drawn */
static void splash_row(struct scope_dl *dl, const char *t, int n, float w, float y, float s, float bright, const struct pose *p)
{
	int passes = bright > 6.0f ? 2 : 1;   /* a shape repeats 16 times at most */

	dl->bright = bright / (float)passes;
	for (int i = 0; i < n * passes; i++) {
		float x = w * (2.0f * (float)(i / passes) / (float)(n - 1) - 1.0f) - s / 2.0f;
		scope_glyph_map(dl, (uint8_t)t[i / passes], x, y, s, p ? pose_map : NULL, p);
	}
	dl->bright = 1.0f;
}

/* One pulse: from base up to peak at the cue, then down again by a half */
static float pulse(int from, int cue, float base, float peak)
{
	float a = since(cue);

	return a < 0.0f ? mix(base, peak, smooth(since(from) / (float)(cue - from))) : peak * (0.5f + 0.5f * exp2f(-a / 9.0f));
}

#define FAR_X (-0.45f)        /* where the title starts */
#define FAR_Y (-0.3f)
#define WATER_Y (-0.4f)
#define TAIL 22               /* pieces of the orb's tail, a frame each */

/* The orb at frame f: falling onto the water, around us on a flat circle
 * that rises, then off to where the title starts */
static void light_at(float f, float *x, float *y, float *size)
{
	float a = f - (float)TC_DROP;

	if (a < 0.0f) {
		float q = clampf(f / (float)TC_DROP, 0.0f, 1.0f);
		*x = 0.0f;
		*y = mix(0.8f, WATER_Y, q * q);
		*size = 0.022f;
		return;
	}
	float w = tc_orb_angle(a), R = 0.72f * smooth(a / 34.0f), k = smooth((a - (float)(TC_SWING - TC_DROP - 22)) / 22.0f);
	float p = 1.0f / (1.0f + 0.5f * R * sinf(w));   /* nearer: larger */

	*x = mix(R * cosf(w) * p, FAR_X, k);
	*y = mix(mix(WATER_Y, 0.05f, smooth(a / 70.0f)) + 0.36f * R * sinf(w) * p, FAR_Y, k);
	*size = mix(0.022f + 0.03f * smooth(a / 34.0f) * p, 0.02f, k);
}

static void light(struct scope_dl *dl)
{
	float x, y, s, a = since(TC_DROP);

	/* Ripples, seen from a little above: ellipses, what the generator does best */
	for (int k = 0; k < 4; k++) {
		float r = 0.013f * (a - 9.0f * (float)k);
		if (r > 0.02f && r < 0.85f) {
			dl->bright = 2.2f * (1.0f - r / 0.85f) / (1.0f + 0.5f * (float)k);
			scope_ellipse(dl, 0.0f, WATER_Y, r, 0.34f * r, 0xFF);
		}
	}
	light_at(now, &x, &y, &s);
	dl->bright = 10.0f * smooth(now / 25.0f);
	scope_circle(dl, x, y, s, 0xFF);
	scope_circle(dl, x, y, 0.45f * s, 0xFF);
	for (int i = 0; i < TAIL; i++) {   /* the tail: where it just was, fading */
		float x1, y1, f = now - (float)(i + 1);
		int n = dl->n;

		if (f < 0.0f) {
			break;
		}
		light_at(f, &x1, &y1, &s);
		dl->bright = 8.0f * (1.0f - (float)i / TAIL) * smooth(now / 25.0f);
		if (hypotf(x - x1, y - y1) > 0.004f) {
			scope_line(dl, x, y, x1, y1);
			if (dl->n > n && i > TAIL / 2) {
				dl->items[n].mask = i > 3 * TAIL / 4 ? 0x05 : 0x0F;
			}
		}
		x = x1;
		y = y1;
	}
	dl->bright = 1.0f;
}

static void title(struct scope_dl *dl)
{
	struct pose p, *turned = NULL;

	if (now < TC_STILL) {
		/* away: 1 far and turned, 0 at the lock with some speed left: it runs past it and swings back */
		const float len = (float)(TC_LOCK - TC_SWING), still = (float)(TC_STILL - TC_LOCK), w = PI / 11.0f;
		float a = since(TC_LOCK), away = cosf(0.5f * PI * since(TC_SWING) / len);

		if (a > 0.0f) {
			away = -0.5f * PI / len / w * sinf(a * w) * expf(-a / 7.0f) * (1.0f - smooth((a - 0.6f * still) / (0.4f * still)));
		}
		p = (struct pose){ cosf(1.25f * away), sinf(1.25f * away), cosf(0.35f * away), sinf(0.35f * away),
				   (1.0f - 0.82f * away) * smooth((since(TC_SWING) + 2.0f) / 12.0f), FAR_X * fmaxf(away, 0.0f), FAR_Y * fmaxf(away, 0.0f) };
		turned = &p;
	}
	float bright = pulse(TC_STILL, TC_PEAK, 1.6f, 9.0f);
	splash_row(dl, "ORBY", 4, SPLASH_W, 0.32f, SPLASH_S, bright, turned);
	splash_row(dl, "ATMOS", 5, SPLASH_W, -0.2f, SPLASH_S, bright, turned);
	if (now >= TC_2Z) {
		float a = since(TC_2Z), size = 1.0f - 0.6f * expf(-a / 3.0f) * cosf(a * 0.4f), s = SPLASH_S * size;
		splash_row(dl, "2Z", 2, 0.15f * size, -0.52f - s, s, pulse(TC_2Z, TC_2Z_PEAK, 2.0f, 14.0f), NULL);
	}
}

static void splash(struct scope_dl *dl)
{
	if (now < TC_SWING) {
		light(dl);
	} else {
		title(dl);
	}
	scope_dl_fill(dl, SPLASH_ORBITS);
}

/* ---- Acts ---- */

static void leader(struct scope_dl *dl)
{
	int k = (int)(since(TC_LEADER) / TC_COUNT);
	float u = fmodf(since(TC_LEADER), TC_COUNT) / TC_COUNT, a = u * SCOPE_TAU;
	char s[2] = { (char)('3' - k), 0 };

	scope_circle(dl, 0.0f, 0.0f, 0.82f, 0xFF);
	scope_circle(dl, 0.0f, 0.0f, 0.72f, 0xFF);
	dl->bright = 2.0f;
	scope_text(dl, s, 0.0f, 0.0f, 0.8f);
	dl->bright = 0.5f;
	scope_line(dl, -0.95f, 0.0f, 0.95f, 0.0f);
	scope_line(dl, 0.0f, -0.95f, 0.0f, 0.95f);
	/* The wipe: the hand and a few behind it */
	for (int i = 0; i < 6; i++) {
		float b = a - 0.07f * (float)i;
		if (b < 0.0f) {
			break;
		}
		dl->bright = i ? 0.4f : 1.5f;
		scope_line(dl, 0.0f, 0.0f, 0.82f * sinf(b), 0.82f * cosf(b));
	}
	dl->bright = 1.0f;
}

static void card(struct scope_dl *dl)
{
	const float x = 0.88f, y = 0.42f;

	scope_line(dl, -x, y, x, y);
	scope_line(dl, x, y, x, -y);
	scope_line(dl, x, -y, -x, -y);
	scope_line(dl, -x, -y, -x, y);
	scope_text(dl, "THE FOLLOWING TRAILER", 0.0f, 0.27f, 0.085f);
	scope_text(dl, "HAS BEEN APPROVED FOR", 0.0f, 0.11f, 0.085f);
	scope_text(dl, "ALL ORBITS", 0.0f, -0.09f, 0.14f);
	scope_text(dl, "BY THE KIWI OF FATE", 0.0f, -0.28f, 0.07f);
}

/* Height of something that bounces at the given cues, over the floor */
static float bounce(void)
{
	static const int16_t B[5] = { TC_B1, TC_B2, TC_B3, TC_B4, TC_B5 };
	const float g = 3.2f / (2.0f * 35.0f * 35.0f);   /* half of it: 1.6 in the first 35 frames */

	if (now < TC_B1) {
		float t = since(TC_FALL);
		return 1.6f - g * t * t;
	}
	for (int k = 0; k < 4; k++) {
		if (now < (float)B[k + 1]) {
			float t = now - (float)B[k];
			return g * t * ((float)(B[k + 1] - B[k]) - t);
		}
	}
	return 0.0f;
}

static void floor_line(struct scope_dl *dl, float w)
{
	if (w > 0.02f) {
		scope_line(dl, -w, FLOOR_Y, w, FLOOR_Y);
	}
}

/* One orb, then three; until the swarm takes them */
static void voices(struct scope_dl *dl)
{
	static const int16_t V[3] = { TC_V1, TC_V2, TC_V3 };
	static const float X[3] = { 0.0f, -0.56f, 0.56f };
	static const int16_t B[5] = { TC_B1, TC_B2, TC_B3, TC_B4, TC_B5 };
	float sq = 0.0f;

	floor_line(dl, 0.8f * smooth(since(TC_FALL) / 25.0f) * (1.0f - smooth(since(TC_SWARM - 12) / 12.0f)));
	for (int k = 0; k < 5; k++) {
		if (now >= (float)B[k]) {
			sq = 0.4f * (1.0f - 0.16f * (float)k) * spring(now - (float)B[k]);
		}
	}
	for (int i = 0; i < 3; i++) {
		float age = since(V[i]);
		struct orb o = { X[i], FLOOR_Y, ORB, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, false };

		if (i && age < 0.0f) {
			continue;
		}
		if (i == 0) {
			float h = bounce();
			o.y += h;
			o.squash = now < TC_V1 ? sq : 0.0f;
			o.ly = now < TC_B1 ? -1.0f : 0.0f;
			if (h > 0.03f) {
				o.mouth = 0.6f;
			}
			o.blink = within(TC_HELLO - 12, TC_HELLO - 7) || within(TC_HELLO + 34, TC_HELLO + 39);
			if (within(TC_HELLO, TC_HELLO + 17)) {
				o.mouth = now < TC_HELLO + 6 || now >= TC_HELLO + 8 ? 0.7f : 0.1f;
				o.y += 0.05f * sinf(since(TC_HELLO) * PI / 17.0f);
			}
			o.lx = age >= 0.0f ? 0.0f : since(TC_HELLO + 45) > 0.0f ? -1.0f : 0.0f;   /* who is that? */
		} else if (age < 14.0f) {   /* out of the first one */
			o.x *= smooth(age / 14.0f);
			o.y += 0.5f * sinf(age * PI / 14.0f);
		}
		if (age >= 0.0f) {   /* it sings */
			o.squash = 0.3f * spring(i ? age - 14.0f : age) + 0.03f * sinf(age * 0.75f);
			o.mouth = 0.75f + 0.2f * sinf(age * 0.75f);
			o.ly = 0.6f;
			for (int k = 0; k < 2; k++) {   /* the sound: arcs over it */
				float p = fmodf(age / 26.0f + 0.5f * (float)k, 1.0f);
				if (age > 14.0f) {
					scope_circle(dl, o.x, o.y + o.r, o.r * (1.2f + 0.8f * p), 0x06);
				}
			}
		}
		o.y += o.r * (1.0f - o.squash);
		draw_orb(dl, &o);
	}
	if (within(TC_B2, TC_V1 - 6)) {
		scope_text(dl, "ONE ORBIT", 0.0f, 0.58f, 0.15f);
	}
	if (now >= TC_V1) {
		scope_text(dl, now < TC_V2 ? "ONE" : now < TC_V3 ? "TWO" : "THREE VOICES", 0.0f, 0.58f, 0.15f);
	}
}

/* Orb i of the swarm: on a tilted circle around the middle, faster and
 * faster, then falling into it */
static void swarm_at(int i, float f, float *x, float *y, float *size)
{
	static const float X[3] = { 0.0f, -0.56f, 0.56f };
	float t = f / (float)(TC_LAND - TC_SWARM), b = rnd(i, 3) * SCOPE_TAU;
	float ph = rnd(i, 0) * SCOPE_TAU + (i & 1 ? 1.0f : -1.0f) * (3.0f + 3.0f * rnd(i, 1)) * (2.0f * t + 4.5f * t * t);
	float R = 0.35f + 0.6f * rnd(i, 2);
	float u = R * cosf(ph), v = R * sinf(ph), z = 0.8f * v;
	float p = 1.0f / (1.0f - 0.55f * z);

	v *= 0.6f;
	*x = (u * cosf(b) - v * sinf(b)) * p;
	*y = (u * sinf(b) + v * cosf(b)) * p;
	*size = 0.045f * p;
	if (i < 3) {   /* the three from the act before */
		float k = smooth(f / 45.0f);
		*x = mix(X[i], *x, k);
		*y = mix(FLOOR_Y + ORB, *y, k);
		*size = mix(ORB, *size, k);
	} else {       /* born in the middle */
		float k = smooth((f - SWARM_EVERY * (float)(i - 2)) / 30.0f);
		*x *= k;
		*y *= k;
		*size *= k;
	}
	float k = 1.0f - smooth((f - (float)(TC_LAND - TC_SWARM - 62)) / 60.0f);
	*x *= k;
	*y *= k;
}

static void swarm(struct scope_dl *dl)
{
	float f = since(TC_SWARM), t = f / (float)(TC_LAND - TC_SWARM);

	/* Rings out of the middle, their arcs turning; at the end they fall back in */
	int rings = (int)(t * 8.0f);
	for (int k = 0; k < rings && k < 6; k++) {
		float p = fmodf(f * 0.004f * (1.0f + 1.5f * t) + (float)k / 6.0f, 1.0f);
		float r = 1.2f * p * p * (1.0f - smooth((t - 0.87f) / 0.13f));
		int turn = (int)(f / (k & 1 ? 5.0f : 4.0f)) & 7;
		uint8_t m = k & 1 ? 0x33 : 0x77;

		if (k & 1) {
			turn = 7 - turn;
		}
		m = (uint8_t)(m << turn | m >> (8 - turn));
		dl->bright = 0.6f;
		if (r > 0.03f) {
			scope_circle(dl, 0.0f, 0.0f, r, m);
		}
	}
	dl->bright = 1.0f;
	for (int i = 0; i < SWARM; i++) {
		float x, y, s, x0, y0, s0;

		if (i >= 3 && f < SWARM_EVERY * (float)(i - 2)) {
			break;
		}
		swarm_at(i, f, &x, &y, &s);
		if (!reach(dl, x, y)) {
			continue;
		}
		if (f > 45.0f && s > 0.01f) {   /* a tail */
			swarm_at(i, f - 2.5f - 3.0f * t, &x0, &y0, &s0);
			float l = hypotf(x - x0, y - y0);
			if (l > s) {
				scope_line(dl, x - (x - x0) * s / l, y - (y - y0) * s / l, x0, y0);
			}
		}
		if (i < 3 && f < 45.0f) {
			struct orb o = { x, y, s, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, false };
			draw_orb(dl, &o);
		} else {
			scope_circle(dl, x, y, s > 0.006f ? s : 0.006f, 0xFF);
		}
	}
	if (t > 0.86f) {   /* it gets tight in there */
		float k = (t - 0.86f) / 0.14f;
		scope_circle(dl, 0.0f, 0.0f, 0.03f + 0.07f * k + 0.015f * sinf(f * 1.7f), 0xFF);
	}
}

/* ---- The hall ---- */

/* The lost orb, once Giana has brought it */
static float letter_x(int k) { return ((float)k - 1.5f) * LOGO_PITCH; }

/* Along the letters' tops: 0 at the first, 3 at the last, with a hop between
 * them; f: frames since the first landing */
static void hop_path(float f, float *x, float *y)
{
	float p = clampf(f / TC_HOP_LEN, 0.0f, 3.0f), h = p - floorf(p);

	if (f < 0.0f) {   /* in from the left, over the audience */
		float q = clampf(1.0f + f / (float)(TC_HOP - TC_ENTER), 0.0f, 1.0f);
		*x = mix(-1.25f, letter_x(0), q);
		*y = mix(0.1f, LOGO_TOP, q) + 1.3f * q * (1.0f - q);
		return;
	}
	*x = letter_x(0) + p * LOGO_PITCH;
	*y = LOGO_TOP + 0.42f * h * (1.0f - h);
}

static bool lost_orb(struct orb *o)
{
	*o = (struct orb){ 0.0f, 0.0f, GAP_R, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, false };
	if (now < TC_LAND + 26) {   /* out of the hall */
		float a = since(TC_LAND);
		o->x = -0.055f * a;
		o->y = 0.062f * a - 0.0006f * a * a;
		o->roll = 0.35f * a;
		return true;
	}
	if (now < TC_ENTER) {
		return false;
	}
	if (now < TC_KICK + 2) {   /* ahead of her; at the end it stands on the Y's right arm and looks down */
		float f = since(TC_HOP) + 5.0f;
		hop_path(f, &o->x, &o->y);
		float wait = since(TC_HOP + 3 * TC_HOP_LEN - 4);
		o->x += 0.12f;
		o->y += GAP_R;
		o->roll = -(o->x + 1.25f) / GAP_R;
		if (f > 3.0f * TC_HOP_LEN) {
			o->roll = 0.16f * sinf(wait * 0.45f);
			o->lx = wait < 18.0f ? 1.0f : -1.0f;   /* down there? ... oh no */
			o->ly = wait < 18.0f ? -1.0f : 0.0f;
			o->mouth = wait < 18.0f ? 0.2f : 0.9f;
		}
		return true;
	}
	if (now < TC_IN) {
		float q = since(TC_KICK + 2) / (float)(TC_IN - TC_KICK - 2), x0 = letter_x(3) + 0.12f, y0 = LOGO_TOP + GAP_R;
		o->x = mix(x0, GAP_X, q);
		o->y = mix(y0, GAP_Y, q) + 1.5f * q * (1.0f - q);
		o->roll = -q * 2.0f * SCOPE_TAU;
		return true;
	}
	float a = since(TC_IN);
	o->x = GAP_X;
	o->y = GAP_Y;
	o->squash = 0.35f * spring(a);
	o->mouth = -1.0f;
	if (now >= TC_CHORD && now < TC_FADE) {
		o->squash += 0.1f * sinf(since(TC_CHORD) * 0.4f);
		o->mouth = 0.8f;
	}
	o->blink = fmodf(a, 190.0f) > 184.0f;
	return true;
}

/* What the audience looks at; false: nothing in particular */
static bool attraction(float *x, float *y)
{
	struct orb o;

	if (now < TC_DOWN - 25) {
		*x = 0.0f;
		*y = 0.15f;
		return true;
	}
	if (within(TC_COUGH, TC_COUGH + 40)) {
		float a = PI / 2.0f - SCOPE_TAU * (float)COUGHER / SEATS;
		*x = SEAT_R * cosf(a);
		*y = SEAT_R * sinf(a);
		return true;
	}
	if (now >= TC_ENTER && now < TC_CHORD && lost_orb(&o)) {
		*x = o.x;
		*y = o.y;
		return true;
	}
	*x = GAP_X;
	*y = GAP_Y;
	return now < TC_CRICKET1 - 10 || now >= TC_CHORD;
}

static void audience(struct scope_dl *dl)
{
	float ax, ay, out = since(TC_LAND);
	bool look = attraction(&ax, &ay);
	float open = 1.0f - exp2f(-out / 3.0f) * cosf(out * 0.35f);   /* they fly to their seats */

	for (int i = 0; i < SEATS; i++) {
		float a = PI / 2.0f - SCOPE_TAU * (float)i / SEATS, R = SEAT_R * open, s = SEAT_SIZE, dx, dy, back = 0.0f;

		if (now >= TC_CHORD && now < TC_FADE + 20) {   /* the wave goes round */
			R -= 0.05f * fabsf(sinf(since(TC_CHORD) * 0.16f - (float)i * SCOPE_TAU * 2.0f / SEATS));
		}
		if (i == COUGHER) {
			R -= 0.1f * (fmaxf(0.0f, sinf(since(TC_COUGH) * PI / 7.0f)) * (within(TC_COUGH, TC_COUGH + 7) ? 1.0f : 0.0f) +
			             fmaxf(0.0f, sinf(since(TC_COUGH + 11) * PI / 7.0f)) * (within(TC_COUGH + 11, TC_COUGH + 18) ? 1.0f : 0.0f));
		}
		float x = R * cosf(a), y = R * sinf(a);
		if (look) {
			dx = ax - x;
			dy = ay - y;
			if (i == COUGHER && within(TC_COUGH, TC_COUGH + 40)) {   /* it wasn't me */
				dx = 0.0f;
				dy = 1.0f;
			}
		} else {       /* bored: here and there, each in its own time */
			int k = (int)((now + 60.0f * rnd(i, 5)) / 34.0f);
			float b = rnd(i + 64 * k, 6) * SCOPE_TAU;
			dx = cosf(b);
			dy = sinf(b);
		}
		scope_circle(dl, x, y, s, 0xFF);
		/* IF YOU TURN AROUND: they do, one after the other */
		back = smooth((since(TC_TURN + 8) - 0.8f * (float)i) / 8.0f);
		if (back > 0.95f || fmodf(now + 200.0f * rnd(i, 7), 200.0f) < 5.0f) {
			continue;   /* from behind, or a blink */
		}
		float l = fmaxf(hypotf(dx, dy), 0.001f);
		scope_circle(dl, x + s * mix(0.5f * dx / l, cosf(a), back), y + s * mix(0.5f * dy / l, sinf(a), back), 0.009f, 0xFF);
	}
}

static void logo(struct scope_dl *dl)
{
	static const char W[4] = { 'O', 'R', 'B', 'Y' };
	static const char SUB[] = "SURROUND 1.";
	float a = since(TC_LAND), zoom = 1.0f + 2.2f * exp2f(-a / 2.5f), sing = now >= TC_CHORD && now < TC_FADE ? since(TC_CHORD) : -1.0f;

	for (int k = 0; k < 4; k++) {
		float s = LOGO_S * zoom, y = LOGO_Y;

		y -= 0.05f * spring(since(TC_HOP + k * TC_HOP_LEN));   /* she lands on it */
		y -= 0.045f * smooth(since(TC_DOWN) / TC_DOWN_LEN) * (float)(k & 1 ? 1 : 0) * (1.0f - smooth(since(TC_ENTER) / 15.0f));   /* they droop */
		if (sing >= 0.0f) {
			y += 0.03f * spring(sing) + 0.012f * sinf(sing * 0.5f + 1.6f * (float)k);
		}
		scope_glyph(dl, (uint8_t)W[k], letter_x(k) * zoom - s / 2.0f, y + LOGO_S * (1.0f - zoom), s);
	}
	float x = SUB_X;
	for (int k = 0; SUB[k] && a > 18.0f + 2.0f * (float)k; k++) {
		float pop = spring(a - 18.0f - 2.0f * (float)k);
		scope_glyph(dl, (uint8_t)SUB[k], x, SUB_Y + 0.05f * pop, SUB_S);
		x += (scope_font_width((uint8_t)SUB[k]) + 0.5f) * SUB_S;
	}
	/* The empty place: dashed, blinking from when it is noticed */
	if (a > 50.0f && now < TC_IN && (now < TC_DOWN - 25 || fmodf(now, 30.0f) < 18.0f)) {
		scope_circle(dl, GAP_X, GAP_Y, GAP_R, 0x55);
	}
}

static void shock(struct scope_dl *dl, float a, float x, float y)
{
	for (int k = 0; k < 4; k++) {
		float r = 0.05f * (a - 3.5f * (float)k);
		if (r > 0.02f && r < 1.3f) {
			scope_circle(dl, x, y, r, 0xFF);
		}
	}
}

/* Popcorn, thrown from the seats at the bottom */
static void popcorn(struct scope_dl *dl)
{
	for (int i = 0; i < POPCORN; i++) {
		float t = since(TC_CHORD) - 34.0f * rnd(i, 10);

		for (; t > 62.0f && now < TC_FADE - 30; t -= 62.0f) {}
		if (t < 0.0f || t > 62.0f) {
			continue;
		}
		float x = 1.3f * (rnd(i, 11) - 0.5f) + 0.011f * (rnd(i, 12) - 0.5f) * t;
		float y = -0.82f + (0.042f + 0.016f * rnd(i, 13)) * t - 0.00085f * t * t, s = 0.016f;

		scope_circle(dl, x, y, s, 0xFF);
		scope_circle(dl, x + 1.2f * s, y + 0.8f * s, 0.8f * s, 0xFF);
	}
}

/* ---- Giana: her 24 x 24 pixels, y down, the ground at 22.4; feet at gx, gy; m: 1 looks right, -1 left ---- */
static float gx, gy, gm, gs = GIANA_S;

static void gline(struct scope_dl *dl, float x1, float y1, float x2, float y2)
{
	scope_line(dl, gx + (x1 - 12.0f) * gm * gs, gy + (22.4f - y1) * gs, gx + (x2 - 12.0f) * gm * gs, gy + (22.4f - y2) * gs);
}

static void gpath(struct scope_dl *dl, const float (*p)[2], int n)
{
	for (int i = 1; i < n; i++) {
		gline(dl, p[i - 1][0], p[i - 1][1], p[i][0], p[i][1]);
	}
}

static void gellipse(struct scope_dl *dl, float x, float y, float rx, float ry, uint8_t mask)
{
	scope_ellipse(dl, gx + (x - 12.0f) * gm * gs, gy + (22.4f - y) * gs, rx * gs, ry * gs, mask);
}

#define GPATH(...) do { \
		static const float p_[][2] = { __VA_ARGS__ }; \
		gpath(dl, p_, (int)(sizeof p_ / sizeof p_[0])); \
	} while (0)

/* punk: how far her spikes stand out, 0: the bow and the skirt */
static void giana(struct scope_dl *dl, float run, float kick, float arm, float punk)
{
	static const float spikes[][2] = {   /* around 12, 8: from the forehead over the top and down the back */
		{ 6.6f, 6.6f }, { 9.6f, 4.6f }, { 5.6f, 3.8f }, { 7.2f, 0.0f }, { 2.6f, 2.4f }, { 1.4f, -1.2f },
		{ -1.8f, 2.0f }, { -5.0f, -0.8f }, { -5.4f, 3.2f }, { -10.2f, 2.2f }, { -8.0f, 6.0f }, { -12.2f, 7.2f },
		{ -8.8f, 9.4f }, { -12.2f, 12.0f }, { -8.4f, 12.4f }, { -10.4f, 16.4f }, { -5.0f, 13.4f }
	};
	float hem = punk > 0.0f ? 17.6f : 18.6f;

	if (punk > 0.0f) {
		for (int i = 1; i < (int)(sizeof spikes / sizeof spikes[0]); i++) {
			gline(dl, 12.0f + spikes[i - 1][0] * punk, 8.0f + (spikes[i - 1][1] - 8.0f) * punk,
			      12.0f + spikes[i][0] * punk, 8.0f + (spikes[i][1] - 8.0f) * punk);
		}
		gellipse(dl, 12.0f, 8.6f, 7.4f, 5.2f, gm > 0.0f ? 0x30 : 0xC0);
		GPATH({ 9.5f, 13.4f }, { 12.5f, 8.0f }, { 18.6f, 6.6f });
		GPATH({ 9.6f, 13.8f }, { 8.4f, 17.6f }, { 15.6f, 17.6f }, { 14.4f, 13.8f });
	} else {
		gellipse(dl, 12.0f, 8.6f, 7.4f, 5.2f, 0xFF);
		GPATH({ 9.5f, 2.6f }, { 5.0f, 0.3f }, { 5.0f, 4.4f }, { 9.5f, 2.6f });   /* the bow */
		GPATH({ 11.5f, 2.6f }, { 16.0f, 0.3f }, { 16.0f, 4.4f }, { 11.5f, 2.6f });
		GPATH({ 9.5f, 2.6f }, { 11.5f, 2.6f });
		GPATH({ 4.7f, 8.0f }, { 3.2f, 14.0f }, { 7.4f, 12.8f });                  /* her hair, the fringe */
		GPATH({ 9.5f, 13.4f }, { 12.5f, 8.0f }, { 19.0f, 6.6f });
		GPATH({ 9.4f, 13.8f }, { 7.0f, 18.6f }, { 17.0f, 18.6f }, { 14.6f, 13.8f });
	}
	gellipse(dl, 16.0f, 9.4f, 0.9f, 1.5f, 0xFF);
	gline(dl, 14.0f, 14.6f, 14.0f + 6.0f * cosf(arm), 14.6f - 6.0f * sinf(arm));
	for (int i = 0; i < 2; i++) {
		float c = cosf(run + PI * (float)i), s = sinf(run + PI * (float)i), hip = i ? 13.6f : 10.4f;
		float heel = hip - 1.4f + (run != 0.0f ? 4.2f * c : 0.0f), y = 22.0f - (run != 0.0f ? 3.0f * fmaxf(0.0f, s) : 0.0f), toe = y;

		if (i && kick > 0.0f) {
			heel = mix(heel, 19.0f, kick);
			y = mix(y, 17.0f, kick);
			toe = y - 2.5f * kick;
		}
		gline(dl, hip, hem, heel, y);
		gline(dl, heel, y, heel + 3.8f, toe);
	}
}

void scope_giana(struct scope_dl *dl, float x, float y, float size, bool right, float run, float kick, float arm, float punk)
{
	gx = x;
	gy = y;
	gm = right ? 1.0f : -1.0f;
	gs = size;
	giana(dl, run, kick, arm, punk);
	gs = GIANA_S;
}

static void act_giana(struct scope_dl *dl)
{
	float f = since(TC_HOP), run = 0.0f, kick = 0.0f, arm = -0.6f, punk = 0.0f;

	hop_path(f, &gx, &gy);
	gm = 1.0f;
	gx -= 0.1f;
	if (f < 3.0f * TC_HOP_LEN) {
		run = f * 0.55f + 0.01f;
		arm = 0.4f * sinf(run);
	} else if (now < TC_KICK + 14) {
		float k = since(TC_KICK);
		kick = k < 0.0f ? -0.5f * smooth((k + 12.0f) / 10.0f) : smooth((k + 1.0f) / 3.0f) * (1.0f - smooth((k - 6.0f) / 8.0f));
		kick = fmaxf(kick, 0.0f);
		gx -= 0.03f * smooth((k + 14.0f) / 8.0f) * (1.0f - smooth(k / 2.0f));   /* a step back, for the swing */
	} else if (now < TC_CHORD) {
		arm = -0.6f + 1.8f * smooth(since(TC_IN - 4) / 8.0f);   /* yes! */
	} else {
		float a = since(TC_CHORD);
		punk = 1.0f + 0.5f * spring(a - 3.0f) - 0.6f * clampf(1.0f - a / 4.0f, 0.0f, 1.0f);
		if (now < TC_FADE) {   /* she dances: the arm on the beat, little jumps */
			punk += 0.05f * sinf(a * 1.1f);
			arm = 0.9f + 0.6f * sinf(a * PI / 8.0f);
			gy += 0.05f * fabsf(sinf(a * PI / 16.0f));
		}
		if (now >= TC_TURN + 12) {   /* she turns around too */
			gm = -1.0f;
		}
	}
	gy -= 0.05f * spring(f - 3.0f * TC_HOP_LEN) * (f >= 3.0f * TC_HOP_LEN ? 1.0f : 0.0f);
	if (!reach(dl, gx - 0.12f, gy + 0.3f)) {
		return;
	}
	giana(dl, run, kick, arm, punk);
}

static void hall(struct scope_dl *dl)
{
	struct orb o;
	float land = since(TC_LAND), chord = since(TC_CHORD);

	logo(dl);
	audience(dl);
	if (now >= TC_ENTER) {
		act_giana(dl);
	}
	if (lost_orb(&o)) {
		draw_orb(dl, &o);
	}
	shock(dl, land, 0.0f, 0.0f);
	if (chord >= 0.0f) {
		shock(dl, chord, GAP_X, GAP_Y);
		popcorn(dl);
	}
	if (within(TC_CRICKET1 + 12, TC_COUGH - 8)) {
		int n = 1 + (int)(since(TC_CRICKET1 + 12) / 22.0f);
		for (int i = 0; i < n && i < 3; i++) {
			scope_circle(dl, 0.1f * (float)(i - 1), TAG_Y, 0.012f, 0xFF);
		}
	}
	if (within(TC_ENTER + 12, TC_KICK - 24)) {
		scope_text(dl, "SORRY, SORRY!", 0.0f, TAG_Y, 0.08f);
	}
	if (within(TC_AROUND, TC_TURN - 12)) {
		scope_text(dl, "ALL AROUND YOU", 0.0f, TAG_Y, 0.11f);
	}
	if (now >= TC_TURN) {
		scope_text(dl, "IF YOU TURN AROUND", 0.0f, TAG_Y, 0.085f);
	}
}

static void draw(struct scope_dl *dl)
{
	if (now < TC_LEADER) {
		splash(dl);
	} else if (now < TC_CARD) {
		leader(dl);
	} else if (now < TC_FALL - 8) {
		card(dl);
	} else if (now < TC_FALL) {
		/* dark */
	} else if (now < TC_SWARM) {
		voices(dl);
	} else if (now < TC_LAND) {
		swarm(dl);
	} else {
		/* The booms shake the picture */
		float a = fminf(since(TC_LAND), now >= TC_CHORD ? since(TC_CHORD) : 1e6f), q = 0.03f * exp2f(-a / 5.0f);
		float ox = dl->ox, oy = dl->oy;

		if (a < 40.0f) {
			dl->ox += q * sinf(now * 2.3f);
			dl->oy += q * cosf(now * 2.9f);
		}
		hall(dl);
		dl->ox = ox;
		dl->oy = oy;
	}
}

void trailer_draw(struct scope_dl *dl)
{
	float x = dl->gain_x, y = dl->gain_y, r = dl->round_r;

	if (r > 0.0f) {   /* a tube: all of it larger, by the gain */
		dl->gain_x = (x > 0.0f ? x : 1.0f) * TUBE_ZOOM;
		dl->gain_y = (y > 0.0f ? y : 1.0f) * TUBE_ZOOM;
		dl->round_r = r / TUBE_ZOOM;
	}
	draw(dl);
	dl->gain_x = x;
	dl->gain_y = y;
	dl->round_r = r;
}
