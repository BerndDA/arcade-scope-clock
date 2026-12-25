/* The hero, drawn by hand and posed by the game's pose number ($13E0): smwhero.h. Up is negative, 0 his soles */
#include "smwhero.h"

#include <math.h>

#include "smwdraw.h"

static float hx, hy, hf;   /* the middle between his feet; facing, 1: right */
static void limb(float x1, float y1, float x2, float y2) { smw_line(hx + x1 * hf, hy + y1, hx + x2 * hf, hy + y2, SMW_HERO); }
static uint8_t turned(uint8_t m)   /* a mask mirrored: the eighths run from the left over the top */
{
	if (hf > 0.0f) return m;
	uint8_t r = 0;
	for (int k = 0; k < 8; k++) if (m >> k & 1) r |= (uint8_t)(1u << ((11 - k) & 7));
	return r;
}
static void bow(float x, float y, float rx, float ry, uint8_t mask) { smw_arc(hx + x * hf, hy + y, rx, ry, turned(mask), SMW_HERO); }

enum { SIDE, FRONT, BACK };
static void head(int view, float x, float n)   /* n: the neck's height */
{
	bow(x - 0.5f, n - 8.8f, 6.6f, 5.6f, SMW_TOP);
	if (view == BACK) { bow(x - 0.5f, n - 7.5f, 6.2f, 7.0f, SMW_BOTTOM); limb(x - 7.1f, n - 8.6f, x + 6.1f, n - 8.6f); return; }
	bow(x - 0.3f, n - 7.0f, 6.0f, 6.4f, SMW_BOTTOM);
	if (view == FRONT) {
		limb(x - 7.5f, n - 8.6f, x + 6.5f, n - 8.6f);
		bow(x - 0.5f, n - 4.6f, 2.0f, 1.7f, 0xFF);
		limb(x - 2.8f, n - 7.4f, x - 2.8f, n - 5.2f);
		limb(x + 1.8f, n - 7.4f, x + 1.8f, n - 5.2f);
		limb(x - 4.4f, n - 2.4f, x + 3.4f, n - 2.4f);
		return;
	}
	limb(x + 1.0f, n - 9.0f, x + 9.4f, n - 8.2f);
	limb(x - 7.0f, n - 8.6f, x - 3.6f, n - 7.2f);
	bow(x + 7.0f, n - 5.0f, 2.3f, 1.9f, 0xFF);
	limb(x + 3.0f, n - 7.6f, x + 3.0f, n - 4.8f);
	limb(x + 2.0f, n - 2.3f, x + 7.8f, n - 2.6f);
}

static void shoe(float x, float y, float up) { bow(x + 0.8f, y - 1.5f - up, 2.9f, 1.5f, 0xFF); }

bool smw_hero(int pose, float x, float y, bool right, bool big, bool rides)
{
	const float n = big ? -14.5f : -7.0f, hip = big ? -6.5f : -4.0f, w = big ? 5.2f : 4.2f;
	float leg[2] = {-2.6f, 2.6f}, lift[2] = {0.0f, 0.0f}, hand[2][2] = {{-4.4f, -8.0f}, {4.6f, -8.0f}}, lean = 0.0f;
	int view = SIDE;
	hx = x; hy = y; hf = right ? 1.0f : -1.0f;
	if (!big) { hand[0][1] = hand[1][1] = -4.5f; }
	switch (pose) {
	case 0x00: case 0x03: case 0x07: case 0x44: case 0x46: break;
	case 0x01: case 0x08: leg[0] = -5.0f; leg[1] = 5.2f; lift[0] = 1.8f; break;
	case 0x02: case 0x09: leg[0] = -0.8f; leg[1] = 1.6f; lift[0] = 1.2f; break;
	case 0x04: leg[0] = -6.4f; leg[1] = 6.0f; lift[0] = 2.6f; lean = 1.2f; goto arms;
	case 0x05: leg[0] = -1.6f; leg[1] = 2.4f; lift[0] = 2.0f; lean = 1.2f; goto arms;
	case 0x06: leg[0] = -4.0f; leg[1] = 4.2f; lift[1] = 1.8f; lean = 1.2f;
	arms:
		hand[0][0] = -8.6f; hand[1][0] = 9.0f;
		hand[0][1] = hand[1][1] = n + 3.6f;
		break;
	case 0x0B:   /* up, a fist first */
		leg[0] = -4.6f; leg[1] = 4.0f; lift[0] = 1.0f; lift[1] = 3.4f;
		hand[1][0] = 7.6f; hand[1][1] = n - 9.0f; hand[0][1] = n + 5.0f;
		break;
	case 0x0C:
		leg[0] = -7.0f; leg[1] = 6.6f; lift[0] = 3.0f; lift[1] = 3.0f;
		hand[0][0] = -9.0f; hand[1][0] = 9.0f; hand[0][1] = hand[1][1] = n + 1.5f;
		break;
	case 0x24:   /* down, arms up */
		leg[0] = -4.4f; leg[1] = 4.6f; lift[0] = 2.2f;
		hand[0][0] = -8.0f; hand[1][0] = 8.0f; hand[0][1] = hand[1][1] = n - 1.0f;
		break;
	case 0x0D:   /* he brakes: he looks the other way */
		leg[0] = 0.6f; leg[1] = 7.0f; lift[1] = 1.0f; lean = -2.0f;
		hand[0][0] = -7.0f; hand[0][1] = n + 2.0f;
		break;
	case 0x0E: leg[0] = -2.0f; leg[1] = 7.6f; lift[1] = 2.4f; lean = -0.8f; break;   /* a kick */
	case 0x0F: case 0x25: view = FRONT; break;
	case 0x45: view = BACK; break;
	case 0x3C: case 0x1D:   /* down */
		head(SIDE, 0.0f, -2.6f);
		shoe(-3.0f, 0.0f, 0.0f);
		shoe(2.6f, 0.0f, 0.0f);
		smw_hide(hx - 6.0f, hy - 14.0f, hx + 6.0f, hy - 2.0f);
		return true;
	case 0x3E:   /* the end: from the front, all limbs away */
		head(FRONT, 0.5f, n - 1.0f);
		limb(-2.8f, n + 1.0f, -7.0f, n - 2.0f); limb(2.8f, n + 1.0f, 7.0f, n - 2.0f);
		limb(-2.6f, n + 1.0f, -2.6f, hip + 2.0f); limb(2.6f, n + 1.0f, 2.6f, hip + 2.0f);
		shoe(-5.6f, 0.0f, 1.0f); shoe(4.0f, 0.0f, 1.0f);
		return true;
	default: return false;
	}
	head(view, lean, n);
	const float s = lean * 0.6f;
	limb(s - w * 0.7f, n, -w * 0.85f, hip); limb(s + w * 0.7f, n, w * 0.85f, hip);
	if (big) {   /* the dungarees: their edge, a strap, a button */
		limb(s - w * 0.8f, n + 4.6f, s + w * 0.8f, n + 4.6f);
		if (view != BACK) limb(s + 1.6f, n + 4.6f, s + 0.8f, n + 0.6f);
	}
	for (int i = 0; i < 2; i++) {
		const float d = i ? 1.0f : -1.0f;
		if (hand[i][0] * d > 6.0f || hand[i][1] < n) limb(s + d * w * 0.6f, n + 1.8f, hand[i][0] - d * 1.6f, hand[i][1]);
		bow(hand[i][0] + s, hand[i][1], 2.0f, 1.9f, 0xFF);
		if (rides) continue;
		limb(d * w * 0.5f, hip, leg[i], -2.6f - lift[i]);
		shoe(leg[i], 0.0f, lift[i]);
	}
	smw_hide(hx - 6.0f, hy + n - 13.5f, hx + 6.0f, hy - 2.5f);
	return true;
}
