/* See song.h */
#include "song.h"

#include <math.h>

bool song_load(struct song *s, const uint8_t *file, size_t size, uint32_t rate)
{
	s->xm = xmc_is(file, size);
	return s->xm ? xmc_load(&s->xmc, file, size, rate) : mod_load(&s->mod, file, size, rate);
}
uint32_t song_length(struct song *s) { return s->xm ? s->xmc.length : mod_length(&s->mod); }
void song_run(struct song *s, float *out, int n)
{
	if (s->xm) xmc_run(&s->xmc, out, n);
	else mod_run(&s->mod, out, n);
}

void song_picture(const struct song *s, struct scope_mod *p)
{
	const float samples = (float)(s->xm ? s->xmc.rate : s->mod.rate) * 0.008f;
	const int middle = SCOPE_MOD_ROWS / 2;

	p->channels = song_channels(s);
	p->row = s->xm ? s->xmc.row : s->mod.row;
	p->rows = s->xm ? xmc_rows_now(&s->xmc) : 64;
	for (int c = 0; c < p->channels; c++) {
		float w[SCOPE_MOD_WAVE];
		struct xmc_cell e[SCOPE_MOD_ROWS];
		if (s->xm) {
			xmc_look(&s->xmc, c, w, SCOPE_MOD_WAVE, samples);
			xmc_rows(&s->xmc, c, p->row - middle, SCOPE_MOD_ROWS, e);
		} else mod_look(&s->mod, c, w, SCOPE_MOD_WAVE, samples);
		for (int i = 0; i < SCOPE_MOD_WAVE; i++) p->wave[c][i] = (int8_t)(127.0f * fmaxf(-1.0f, fminf(1.0f, w[i])));
		for (int r = 0; r < SCOPE_MOD_ROWS; r++) {
			struct scope_mod_cell *const to = &p->cell[r][c];
			*to = (struct scope_mod_cell){0};
			if (s->xm) {
				if (e[r].note) *to = (struct scope_mod_cell){ e[r].note == 97 ? SCOPE_MOD_OFF : (uint8_t)(e[r].note + 35), e[r].ins };
				continue;
			}
			const int row = p->row + r - middle;
			if (row < 0 || row > 63) continue;
			const struct mod_cell m = mod_cell(&s->mod, row, c);
			if (m.note >= 12) *to = (struct scope_mod_cell){ (uint8_t)m.note, m.sample };
		}
	}
}
