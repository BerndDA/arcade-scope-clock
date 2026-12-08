/*
 * A menu page, see scope.h: the look of the ESP32 XY game's menu. What the
 * lines mean and do is the firmware's.
 */
#include "scope.h"

#define VISIBLE 9   /* lines on screen; the list scrolls */

static void text_left(struct scope_dl *dl, const char *s, float x, float y, float h)
{
	scope_text(dl, s, x + scope_text_width(s, h) / 2, y, h);
}

static void path(struct scope_dl *dl, const float *xy, int n)
{
	for (int i = 0; i + 1 < n; i++) scope_line(dl, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3]);
}

/* An arrowhead pointing left (dir -1) or right (dir 1) with its tip at x */
static void chevron(struct scope_dl *dl, float x, float y, float h, int dir)
{
	float xy[] = {x - (float)dir * h * .45f, y + h / 2, x, y, x - (float)dir * h * .45f, y - h / 2};
	path(dl, xy, 3);
}

void scope_menu_draw(struct scope_dl *dl, const char *title, const struct scope_menu_line *lines, int n, int sel,
                     int *top, const char *hint)
{
	const float H = .085f, PITCH = .15f, TOP = .58f, LX = -.78f, VX = .2f, AX = .85f;

	scope_text(dl, title, 0, .83f, .13f);
	/* Scroll so the chosen line is on screen, with a line of context where there is one */
	if (sel < *top + 1) *top = sel - 1;
	if (sel > *top + VISIBLE - 2) *top = sel - VISIBLE + 2;
	if (*top > n - VISIBLE) *top = n - VISIBLE;
	if (*top < 0) *top = 0;
	for (int i = *top; i < n && i < *top + VISIBLE; i++) {
		float y = TOP - (float)(i - *top) * PITCH;
		const char *v = lines[i].value;

		text_left(dl, lines[i].label, LX, y, H);
		if (!v || !*v) continue;
		text_left(dl, v, VX, y, H);
		if (i == sel && lines[i].edit) {   /* arrows around the value: left/right change it */
			chevron(dl, VX - .06f, y, H, -1);
			chevron(dl, VX + scope_text_width(v, H) + .06f, y, H, 1);
		}
	}
	/* More lines above or below: a small arrowhead on the right */
	if (*top > 0) {
		float xy[] = {AX - .04f, TOP - .02f, AX, TOP + .03f, AX + .04f, TOP - .02f};
		path(dl, xy, 3);
	}
	if (*top + VISIBLE < n) {
		float yb = TOP - (VISIBLE - 1) * PITCH;
		float xy[] = {AX - .04f, yb + .02f, AX, yb - .03f, AX + .04f, yb + .02f};
		path(dl, xy, 3);
	}
	/* The cursor: a triangle left of the chosen line */
	float y = TOP - (float)(sel - *top) * PITCH, x = LX - .07f;
	float tri[] = {x - .07f, y + .045f, x, y, x - .07f, y - .045f, x - .07f, y + .045f};
	path(dl, tri, 4);
	if (hint) scope_text(dl, hint, 0, -.86f, .07f);
}
