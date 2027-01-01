/* sidplay.h */
#include "sidplay.h"

#include "pico/stdlib.h"
#include "sidchip.h"
#include "slink.h"

#define AHEAD 60                /* samples the DAC has still to play */

/* Another chip: its filter's table takes a while, meanwhile silence. (The clock waits 10 ms before it writes again) */
static void anew(struct sidplay *s)
{
	for (uint32_t i = 0; i < 400; i++) s->put(s->made + i, 0, 0);
	sidchip_start(s->is8580 = s->new_type != 0);
}

void sidplay_start(struct sidplay *s, uint32_t now, uint32_t played, uint32_t hz256)
{
	s->have = s->config = s->samples = false;
	s->new_type = 1;
	s->word = 0;
	s->says = "SNES";
	s->held = 0;
	s->late = 0;
	s->cycle = now - SIDPLAY_LAG;
	s->due = (uint64_t)s->cycle << 32;
	s->each = (1000000ull << 40) / hz256;
	s->made = played + AHEAD;
	anew(s);
}

static enum sidplay_event heard(struct sidplay *s, const struct bus_write *w)
{
	const uint8_t adr = w->adr & 31, val = w->val;

	if (adr <= 0x18) {
		s->word = 0;
		if (!s->samples) sidchip_write(adr, val);
		else if (adr == 0x18) s->held = (int16_t)((val - 128) * 256);
		return SIDPLAY_NONE;
	}
	if (s->config && w->us - s->config_us > 25000) s->config = false;
	if (s->config) {
		if (adr == 0x1E) s->at = val >= 224 ? val - 224 : (uint8_t)(val * 64);
		else if (adr == 0x1D && val == 0xFE) {
			s->config = false;
			if ((s->new_type != 0) != s->is8580) anew(s);
		} else if (adr == 0x1D) {
			if (s->at == 0) s->new_type = val;
			if (s->at == 3 && val <= SLINK_LOUDEST) s->volume = val;
			if (s->at == 51) s->dark = !val;
			s->at++;
		} else if (adr == 0x1F) s->config = false;
		return SIDPLAY_NONE;
	}
	if (adr == 0x1F) {
		if (val == 0xFF) { s->config = true; s->config_us = w->us; s->at = 0; }
		if (val == 0xFC) { s->samples = true; s->held = 0; }
		if (val == 0xFA) s->samples = false;
		if (val == 0xF9 && s->samples) { s->samples = false; s->new_type = 1; anew(s); }
		if (val >= SLINK_LOUD && val <= SLINK_LOUD + SLINK_LOUDEST) s->volume = val & 15;
	}
	/* the words, told apart at their first letter */
	if (adr == 0x19) s->says = val == SLINK_UPDATER[0] ? SLINK_UPDATER : val == SLINK_OWN[0] ? SLINK_OWN : "SNES";
	if (slink_said(s->says, &s->word, adr, val)) { s->word = 0; return s->says[0] == 'S' ? SIDPLAY_TO_SNES : SIDPLAY_ANEW; }
	return SIDPLAY_NONE;
}

bool __not_in_flash_func(sidplay_run)(struct sidplay *s, uint32_t now, uint32_t played, enum sidplay_event *event)
{
	const uint64_t due = s->due + s->each;
	const uint32_t to = (uint32_t)(due >> 32);
	const int32_t behind = (int32_t)(now - SIDPLAY_LAG - to);

	*event = SIDPLAY_NONE;
	if (behind < 0) return false;
	if (behind > SIDPLAY_GONE) {            /* the writes meanwhile all the same, at once */
		s->late++;
		s->cycle = now - SIDPLAY_LAG;
		s->due = (uint64_t)s->cycle << 32;
		s->made = played + AHEAD;
		return true;
	}
	s->due = due;
	const int32_t step = behind > SIDPLAY_LAG / 4 ? 8 : SIDPLAY_STEP;
	while (s->cycle != to) {
		while (s->have || (s->have = s->take(&s->next))) {
			if ((int32_t)(s->next.us - s->cycle) > 0) break;
			s->have = false;
			if ((*event = heard(s, &s->next)) != SIDPLAY_NONE) return true;
		}
		int32_t n = (int32_t)(to - s->cycle);
		if (n > step) n = step;
		if (s->have && n > (int32_t)(s->next.us - s->cycle)) n = (int32_t)(s->next.us - s->cycle);
		if (!s->samples) sidchip_run(n);
		s->cycle += (uint32_t)n;
	}
	/* as loud as its own firmware at 14, in steps without a click */
	const int32_t loud = s->volume * 32768 / SLINK_LOUDEST * 196 / 210;
	if (s->gain < loud) { s->gain += 128; if (s->gain > loud) s->gain = loud; }
	else if (s->gain > loud) { s->gain -= 128; if (s->gain < loud) s->gain = loud; }
	const int16_t out = (int16_t)(((s->samples ? s->held : sidchip_sample()) * s->gain + 16384) >> 15);
	const int32_t a = out < 0 ? -out : out;
	if (a > s->peak) s->peak = a;
	/* each sample has its time in the DAC, one that is late is left out; the two run by the same crystal */
	const int32_t lead = (int32_t)(s->made - played);
	if (behind < 50 && (lead < AHEAD / 2 || lead > AHEAD * 2)) s->made = played + AHEAD;
	else if (lead <= 0) s->late++;
	if ((int32_t)(s->made - played) > 0) s->put(s->made, out, out);
	s->made++;
	return true;
}
