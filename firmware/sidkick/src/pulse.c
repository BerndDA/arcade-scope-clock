/* pulse.h */
#include "pulse.h"

/* Up and down again within `lasts`, from 0 to 256 and back, soft at both ends and at the top */
static int32_t hill(int32_t t, int32_t lasts)
{
	if (t < 0 || t >= lasts) return 0;
	int32_t x = t * 512 / lasts;
	if (x > 256) x = 512 - x;
	return x * x * (768 - 2 * x) >> 16;     /* smoothstep */
}

uint32_t pulse_next(struct pulse_led *l, enum pulse p)
{
	static const uint8_t colour[][3] = { { 0, 6, 40 }, { 40, 13, 0 }, { 0, 40, 6 }, { 40, 0, 0 } };
	uint32_t rgb = 0;
	int32_t high;

	if (l->was != p) { l->was = p; l->at = 0; }     /* each begins at its beginning */
	const int32_t ms = (int32_t)(l->at++ * 1000 / PULSE_HZ);
	switch (p) {
	case PULSE_WRITES: {
		const int32_t t = ms % 1000, second = hill(t - 260, 440) * 5 / 8;
		high = hill(t, 300);
		if (second > high) high = second;
		high = 24 + high * 232 / 256;           /* never quite dark: it is at work */
		break;
	}
	case PULSE_DONE: high = 256; break;
	case PULSE_FAILED: high = ms % 500 < 250 ? 256 : 0; break;
	default: high = 16 + hill(ms % 3000, 3000) * 240 / 256; break;
	}
	for (int i = 0; i < 3; i++) {
		l->c[i] += (colour[p][i] * high - l->c[i]) / 4;         /* some 40 ms behind */
		rgb = rgb << 8 | (uint32_t)((l->c[i] + 128) >> 8);
	}
	return rgb;
}
