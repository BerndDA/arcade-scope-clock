/*
 * Host check of digi.c: a tone through each table, at 16 and 32 kHz, with
 * each noise shaping order; the noise below 4 kHz (where speech is) and in
 * all. At 16 kHz the shaping has little room above the speech band; at
 * 32 kHz the second order must gain at least 9 dB below 4 kHz.
 */
#include <math.h>
#include <stdio.h>

#include "digi.h"

static int HZ;

/* A 4th-order low-pass at 4 kHz (two biquads, Butterworth) */
struct bq { float b0, b1, b2, a1, a2, x1, x2, y1, y2; };
static void bq_lp(struct bq *f, float fc, float q)
{
	float w = 2.0f * 3.14159265f * fc / (float)HZ, al = sinf(w) / (2.0f * q), cw = cosf(w), a0 = 1.0f + al;
	f->b0 = f->b2 = (1.0f - cw) / 2.0f / a0;
	f->b1 = (1.0f - cw) / a0;
	f->a1 = -2.0f * cw / a0;
	f->a2 = (1.0f - al) / a0;
	f->x1 = f->x2 = f->y1 = f->y2 = 0.0f;
}
static float bq_run(struct bq *f, float x)
{
	float y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
	f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y;
	return y;
}

/* Signal-to-noise in dB: below 4 kHz, and in all */
static void run(const struct digi_chip *c, int order, float *band, float *all)
{
	struct digi d;
	struct bq f1, f2;
	double s = 0, nb = 0, na = 0;   /* host check: double for the sums is fine here */

	digi_begin(&d, c, order);
	bq_lp(&f1, 4000.0f, 0.5412f);
	bq_lp(&f2, 4000.0f, 1.3066f);
	for (int i = 0; i < 2 * HZ; i++) {
		float x = 0.8f * sinf(2.0f * 3.14159265f * 440.0f * (float)i / (float)HZ);
		float y = digi_level(c, digi_next(&d, x)) * 2.0f - 1.0f;
		float e = y - x, eb = bq_run(&f2, bq_run(&f1, e));
		if (i < HZ / 10) continue;   /* the filters settle */
		s += (double)x * x;
		na += (double)e * e;
		nb += (double)eb * eb;
	}
	*band = (float)(10.0 * log10(s / nb));
	*all = (float)(10.0 * log10(s / na));
}

int main(void)
{
	const struct digi_chip *chips[] = {&digi_sim6581, &digi_sim8580};
	int bad = 0;

	for (HZ = 16000; HZ <= 32000; HZ *= 2)
		for (int k = 0; k < 2; k++) {
			float b0 = 0.0f;
			for (int order = 0; order <= 2; order++) {
				float band, all;
				run(chips[k], order, &band, &all);
				printf("%2d kHz %-17s shaping %d: %4.1f dB below 4 kHz, %4.1f dB in all\n",
				       HZ / 1000, chips[k]->name, order, (double)band, (double)all);
				if (order == 0) b0 = band;
				if (HZ == 32000 && order == 2 && band < b0 + 9.0f) bad = 1;
			}
		}
	printf(bad ? "digi: noise shaping doesn't help\n" : "digi: all checks passed\n");
	return bad;
}
