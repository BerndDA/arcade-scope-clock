/*
 * WEATHER: the weather now and the next three days, as pictograms; the only text is temperatures and weekdays.
 * See scope.h. A pictogram is laid out in a box of ±1 and drawn from whole orbits where it can be: the sun is a
 * circle, the moon half a circle and half an ellipse, a cloud three arcs (octants) on a line. They move a little
 * (rays turn, rain and snow fall, fog drifts), all with periods that fit into SCOPE_WEATHER_LOOP seconds.
 */
#include "scope.h"

#include <math.h>
#include <stdio.h>

struct at { struct scope_dl *dl; float x, y, s; };   /* a pictogram's middle and half its size */

static void line(const struct at *a, float x1, float y1, float x2, float y2)
{
	scope_line(a->dl, a->x + x1 * a->s, a->y + y1 * a->s, a->x + x2 * a->s, a->y + y2 * a->s);
}
static void ellipse(const struct at *a, float x, float y, float rx, float ry, uint8_t mask)
{
	scope_ellipse(a->dl, a->x + x * a->s, a->y + y * a->s, rx * a->s, ry * a->s, mask);
}
static float part(float x) { return x - floorf(x); }

/* The cloud's three arcs; each ends where the next begins, the outer two on the line at the bottom */
#define BASE -0.4f
static const struct { float x, y, r; uint8_t mask; } puffs[3] = {
	{-0.65f, -0.1f, 0.3f, 0xC3}, {-0.15f, 0.2f, 0.5f, 0x0F}, {0.5985f, -0.0485f, 0.3515f, 0x3E},
};
struct cloud { float x, y, s; };

static bool behind(const struct cloud *c, float x, float y)
{
	if (!c) return false;
	x = (x - c->x) / c->s;
	y = (y - c->y) / c->s;
	for (int i = 0; i < 3; i++) {
		const float dx = x - puffs[i].x, dy = y - puffs[i].y, r = puffs[i].r + 0.06f;
		if (dx * dx + dy * dy < r * r) return true;
	}
	return x > puffs[0].x && x < puffs[2].x && y > BASE - 0.06f && y < puffs[1].y;
}
static void cloud(const struct at *a, const struct cloud *c)
{
	for (int i = 0; i < 3; i++) ellipse(a, c->x + puffs[i].x * c->s, c->y + puffs[i].y * c->s, puffs[i].r * c->s, puffs[i].r * c->s, puffs[i].mask);
	line(a, c->x + puffs[0].x * c->s, c->y + BASE * c->s, c->x + puffs[2].x * c->s, c->y + BASE * c->s);
}

/* The octants of an ellipse that the cloud in front leaves */
static uint8_t seen(const struct cloud *c, float x, float y, float rx, float ry, uint8_t mask)
{
	for (int k = 0; k < 8; k++) {
		const float p = ((float)k + 0.5f) * SCOPE_TAU / 8.0f;
		if (behind(c, x - rx * cosf(p), y + ry * sinf(p))) mask &= (uint8_t)~(1u << k);
	}
	return mask;
}

static void sun(const struct at *a, float x, float y, float r, const struct cloud *c, float t)
{
	ellipse(a, x, y, r, r, seen(c, x, y, r, r, 0xFF));
	for (int i = 0; i < 8; i++) {
		const float w = ((float)i / 8.0f + part(t * 0.01f)) * SCOPE_TAU, sx = sinf(w), sy = cosf(w);
		const float in = r * 1.35f, out = r * 1.8f;
		if (!behind(c, x + sx * in, y + sy * in) && !behind(c, x + sx * out, y + sy * out)) line(a, x + sx * in, y + sy * in, x + sx * out, y + sy * out);
	}
}

/* Waxing to the left: half a circle, and half an ellipse as the shadow's edge */
static void moon(const struct at *a, float x, float y, float r, const struct cloud *c)
{
	ellipse(a, x, y, r, r, seen(c, x, y, r, r, 0xC3));
	ellipse(a, x, y, r * 0.45f, r, seen(c, x, y, r * 0.45f, r, 0xC3));
}

static void rain(const struct at *a, int drops, float length, float t)
{
	for (int i = 0; i < drops; i++) {
		const float x = drops > 1 ? -0.5f + 1.05f * (float)i / (float)(drops - 1) : 0.0f;
		const float y = -0.38f - (0.56f - length) * part(t * 0.9f + (float)(i * 3 % 5) * 0.2f);
		line(a, x, y, x - length * 0.35f, y - length);
	}
}

static void snow(const struct at *a, float t)
{
	for (int i = 0; i < 3; i++) {
		const float p = part(t * 0.25f + (float)(i * 2 % 3) / 3.0f), r = 0.11f;
		const float x = -0.45f + 0.45f * (float)i + 0.05f * sinf(p * SCOPE_TAU), y = -0.47f - 0.36f * p;
		for (int k = 0; k < 3; k++) {
			const float w = (float)k * SCOPE_TAU / 6.0f, dx = r * sinf(w), dy = r * cosf(w);
			line(a, x - dx, y - dy, x + dx, y + dy);
		}
	}
}

static void bolt(const struct at *a)
{
	static const float p[][2] = {{0.1f, -0.3f}, {-0.2f, -0.66f}, {0.0f, -0.66f}, {-0.12f, -1.0f}, {0.26f, -0.54f}, {0.06f, -0.54f}, {0.22f, -0.3f}};
	for (int i = 0; i < 6; i++) line(a, p[i][0], p[i][1], p[i + 1][0], p[i + 1][1]);
}

static void fog(const struct at *a, float t)
{
	for (int i = 0; i < 3; i++) {
		const float x = 0.1f * sinf((part(t * 0.1f) + (float)i / 3.0f) * SCOPE_TAU), half = i == 1 ? 0.75f : 0.55f;
		line(a, x - half, -0.38f - 0.22f * (float)i, x + half, -0.38f - 0.22f * (float)i);
	}
}

enum scope_sky scope_weather_sky(int code)
{
	switch (code) {
	case 0: case 1: return SCOPE_SKY_CLEAR;
	case 2: return SCOPE_SKY_PARTLY;
	case 3: return SCOPE_SKY_CLOUDY;
	case 45: case 48: return SCOPE_SKY_FOG;
	case 51: case 53: case 55: case 56: case 57: return SCOPE_SKY_DRIZZLE;
	case 61: case 63: case 65: case 66: case 67: return SCOPE_SKY_RAIN;
	case 80: case 81: case 82: return SCOPE_SKY_SHOWERS;
	case 71: case 73: case 75: case 77: case 85: case 86: return SCOPE_SKY_SNOW;
	case 95: case 96: case 99: return SCOPE_SKY_THUNDER;
	default: return SCOPE_SKY_CLOUDY;
	}
}

void scope_weather_icon(struct scope_dl *dl, enum scope_sky sky, bool night, float x, float y, float size, float t)
{
	const struct at a = {dl, x, y, size};
	static const struct cloud high = {0.05f, 0.3f, 0.9f}, front = {-0.1f, -0.2f, 0.85f}, shower = {-0.1f, 0.15f, 0.8f};

	switch (sky) {
	case SCOPE_SKY_CLEAR:
		if (night) moon(&a, 0.25f, 0.0f, 0.75f, NULL);
		else sun(&a, 0.0f, 0.0f, 0.5f, NULL, t);
		return;
	case SCOPE_SKY_PARTLY:
	case SCOPE_SKY_SHOWERS: {
		const struct cloud *c = sky == SCOPE_SKY_PARTLY ? &front : &shower;
		if (night) moon(&a, 0.62f, c->y + 0.55f, 0.38f, c);
		else sun(&a, 0.45f, c->y + 0.5f, 0.3f, c, t);
		cloud(&a, c);
		if (sky == SCOPE_SKY_SHOWERS) rain(&a, 3, 0.26f, t);
		return;
	}
	case SCOPE_SKY_CLOUDY: {
		/* one more behind it, of which only the top shows */
		static const struct cloud one = {-0.1f, -0.15f, 0.9f};
		ellipse(&a, 0.4f, 0.28f, 0.4f, 0.4f, seen(&one, 0.4f, 0.28f, 0.4f, 0.4f, 0xFF));
		cloud(&a, &one);
		return;
	}
	default:
		break;
	}
	cloud(&a, &high);
	if (sky == SCOPE_SKY_FOG) fog(&a, t);
	else if (sky == SCOPE_SKY_DRIZZLE) rain(&a, 3, 0.12f, t);
	else if (sky == SCOPE_SKY_RAIN) rain(&a, 5, 0.3f, t);
	else if (sky == SCOPE_SKY_SNOW) snow(&a, t);
	else bolt(&a);
}

/* "-3" and a small circle, the digits' middle on x (the font has no degree sign) */
static void degrees(struct scope_dl *dl, int temp, float x, float y, float h)
{
	char s[8];
	snprintf(s, sizeof s, "%d", temp < -99 ? -99 : temp > 99 ? 99 : temp);
	scope_text(dl, s, x, y, h);
	scope_circle(dl, x + scope_text_width(s, h) * 0.5f + h * 0.2f, y + h * 0.4f, h * 0.11f, 0xFF);
}

void scope_scene_weather(struct scope_dl *dl, const struct scope_weather *w, float t)
{
	static const char *const days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
	const int thin = dl->thin;

	dl->thin = SCOPE_TEXT_THIN;   /* the small ones' short strokes no brighter than the rest */
	scope_weather_icon(dl, scope_weather_sky(w->code), w->night, -0.42f, 0.46f, 0.42f, t);
	degrees(dl, w->temp, 0.42f, 0.46f, 0.36f);
	for (int i = 0; i < SCOPE_WEATHER_DAYS; i++) {
		const float x = 0.64f * (float)(i - 1);
		scope_text(dl, days[(unsigned)w->day[i].wday % 7], x, 0.0f, 0.11f);
		scope_weather_icon(dl, scope_weather_sky(w->day[i].code), false, x, -0.37f, 0.2f, t);
		degrees(dl, w->day[i].high, x, -0.68f, 0.12f);
		degrees(dl, w->day[i].low, x, -0.86f, 0.08f);
	}
	dl->thin = thin;
}
