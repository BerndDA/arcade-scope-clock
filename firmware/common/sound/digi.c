/*
 * Sampled sound on the SID, see digi.h.
 */
#include "digi.h"

void digi_setup(const struct digi_chip *c, void (*write)(uint8_t reg, uint8_t val))
{
	for (int i = 0; i < 3; i++) {
		uint8_t b = (uint8_t)(i * 7);
		write(b, 0);        /* frequency */
		write(b + 1, 0);
		write(b + 2, 0);    /* pulse width */
		write(b + 3, 0);
		write(b + 5, 0x00); /* attack, decay: the fastest */
		write(b + 6, (uint8_t)(c->sustain[i] << 4));
		write(b + 4, 0x49); /* test bit (the pulse stays high), pulse, gate */
	}
	write(0x15, 0x07);   /* the highest cutoff: the low-pass settles at once */
	write(0x16, 0xFF);
	write(0x17, c->route);
	write(0x18, c->d418[c->n / 2]);
}

void digi_begin(struct digi *d, const struct digi_chip *c, int order)
{
	d->c = c;
	d->order = order;
	d->e1 = d->e2 = 0.0f;
}

uint8_t digi_next(struct digi *d, float x)
{
	const struct digi_chip *c = d->c;
	float w = 0.5f + 0.5f * x;

	if (d->order == 1) w -= d->e1;
	else if (d->order == 2) w -= 2.0f * d->e1 - d->e2;
	if (w < 0.0f) w = 0.0f;
	if (w > 1.0f) w = 1.0f;

	/* The nearest level: the first at or above w, or the one below it */
	int lo = 0, hi = c->n - 1;
	while (lo < hi) {
		int m = (lo + hi) / 2;
		if (c->level[m] < w) lo = m + 1;
		else hi = m;
	}
	if (lo > 0 && w - c->level[lo - 1] < c->level[lo] - w) lo--;

	/* The error fed back; held small, so a clipped peak doesn't ring on */
	float e = c->level[lo] - w;
	if (e > 0.05f) e = 0.05f;
	if (e < -0.05f) e = -0.05f;
	d->e2 = d->e1;
	d->e1 = e;
	return c->d418[lo];
}

float digi_level(const struct digi_chip *c, uint8_t d418)
{
	for (int i = 0; i < c->n; i++)
		if (c->d418[i] == d418) return c->level[i];
	return 0.0f;
}
