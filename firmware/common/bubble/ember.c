#include "ember.h"

struct pen {
	struct scope_dl *dl;
	float x, y, dx, dy;
};

static void path(const struct pen *p, const float *v, unsigned n)
{
	for (unsigned i = 2; i < n; i += 2)
		scope_line(p->dl, p->x + p->dx * v[i-2], p->y - p->dy * v[i-1],
		           p->x + p->dx * v[i], p->y - p->dy * v[i+1]);
}

#define P(...) path(p, (const float[]){__VA_ARGS__}, sizeof((const float[]){__VA_ARGS__}) / sizeof(float))

static void arc(const struct pen *p, float x, float y, float rx, float ry, uint8_t mask)
{
	const bool left = p->dx < 0;
	if (left) {   /* reflect octants within each half: 0 <-> 3, 4 <-> 7 */
		mask = (uint8_t)(((mask & 0x55) << 1) | ((mask & 0xaa) >> 1));
		mask = (uint8_t)(((mask & 0x33) << 2) | ((mask & 0xcc) >> 2));
	}
	scope_ellipse(p->dl, p->x + p->dx*x, p->y - p->dy*y, rx*(left ? -p->dx : p->dx), ry*p->dy, mask);
}

static void head(const struct pen *p, bool hit)
{
	P(6,12, 8.5f,7.1f, 6.7f,4.9f, 10.1f,5.4f, 8.8f,1.1f, 13,3.8f);
	arc(p,13,7.8f,4.3f,4,0x0c);
	P(17.3f,7.8f, 20.2f,7.3f);
	arc(p,20.2f,9.2f,2.5f,1.9f,0x3c);
	P(20.2f,11.1f, 17.4f,11.5f, 15.6f,10.8f);
	P(19.8f,11.2f, 19,12.7f, 18.4f,11.4f);
	P(20.8f,11.1f, 19.9f,13, 17.4f,13.7f);
	arc(p,14,16.4f,4.8f,3.8f,0x08);
	if (hit) {
		P(12.8f,6.3f, 15.2f,8.9f);
		P(15.2f,6.3f, 12.8f,8.9f);
	} else {
		arc(p,14,7.6f,1.55f,1.95f,0xff);
		P(14.55f,7.4f, 14.55f,8.3f);
	}
	P(20.7f,8.6f, 21.3f,8.8f);
	P(13.9f,14.5f, 12.8f,11.9f, 8.2f,9.4f, 9.2f,13.2f, 10.8f,12.9f, 11.7f,14.8f, 13.9f,14.5f);
}

static void blowing(const struct pen *p, float jaw)
{
	P(6,12, 8,7.5f, 6,5.6f, 9.2f,5.6f, 7.4f,1.7f, 12,3.2f);
	arc(p,12,6.4f,4.3f,3.2f,0x0c);
	P(16.3f,6.4f, 19,5.5f, 20.3f,4.4f, 21.4f,4.8f, 20.9f,6.4f, 17.8f,8.2f);
	P(17.8f,8.2f, 20.5f,7.6f+jaw, 20.9f,8.6f+jaw, 19.2f,9.9f+jaw, 15.5f,11.1f);
	P(15.5f,11.1f, 16.2f,12.8f, 17.7f,14);
	arc(p,15,16.4f,3.8f,3.4f,0x08);
	P(10.9f,6.6f, 13.8f,6.9f, 11.5f,8.1f);
	P(13.5f,14, 12.4f,11, 8.1f,8.6f, 9,12.7f, 10.5f,12.3f, 11.3f,14.3f, 13.5f,14);
}

void ember_draw(struct scope_dl *dl, float x, float y, float unit, unsigned pose)
{
	static const struct { float dip, near_x, near_y, far_x, far_y, lag; } step[] = {
		{0.55f,14,20.2f,17.5f,20.2f,-0.5f}, {0,12,20.2f,19.5f,17.6f,0.3f},
		{0.55f,10,20.2f,21.5f,20.2f,0.7f}, {0,12,18,19.5f,20.2f,-0.1f},
	};
	static const float squash[] = {0.72f, 0.88f, 1, 0.84f, 0.78f, 0.84f, 0.9f};
	const bool blow = pose >= 8 && pose < 12, hit = pose >= 12;
	const bool left = pose < 8 ? (pose & 4) != 0 : blow && (pose & 2);
	const float sy = hit ? unit * squash[pose - 12] : unit;
	const unsigned k = blow || hit ? 0 : pose % 4;
	const float dip = blow ? 0 : step[k].dip, lag = step[k].lag;
	struct pen body = {dl, left ? x + 24*unit : x, y - 20.2f*(unit - sy), left ? -unit : unit, sy};
	struct pen upper = body;
	const struct pen *p = &body;

	upper.y -= dip * sy;
	if (blow) blowing(&upper, pose & 1 ? 1.1f : 0);
	else head(&upper, hit);

	const float a = step[k].near_x, b = step[k].near_y, c = step[k].far_x, d = step[k].far_y;
	P(6,12+dip, 5,15.5f+dip, 3.2f,15+lag, 0.9f,12.7f+2*lag, 1.7f,16.9f+lag, 4.1f,18.4f+lag, 7.4f,18+dip);
	P(18.8f,16.4f+dip, c-1.4f,d-1.6f, c,d-1.6f);
	arc(p,c,d-.8f,1,.8f,0x3c);
	P(c,d, c-2.8f,d, 14,17.6f+dip);
	arc(p,9.8f,17.2f+dip,2.7f,2.7f,0x0f);
	P(7.1f,17.2f+dip, a-4.2f,b, a,b);
	arc(p,a,b-.75f,1,.75f,0x3c);
	P(a,b-1.5f, a-1.4f,b-1.5f, 12.5f,17.2f+dip);
}
