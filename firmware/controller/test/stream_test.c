/*
 * Host test of stream.c: square waves, SYNC, LDAC, octant blanking, the DAC
 * words one orbit ahead, repeats, settling after a change, the switch to a
 * new list at the end of the old one, dark orbits without a list, and the
 * Y/X trim of the circles (cos_x, cos_y), SIZE, the dark orbit before a
 * long jump, and the cosine square's phase (tilted ellipses).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "stream.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint8_t pin(const uint32_t *orbit, int step) { return (uint8_t)(orbit[step / 4] >> (8 * (step % 4))); }

static struct scope_dl lists[2];
static int want = 0, calls = 0;
static const struct scope_dl *frame(void *ctx) { (void)ctx; calls++; return want < 0 ? NULL : &lists[want]; }

static void add(struct scope_dl *dl, uint16_t sx, uint8_t mux, uint8_t mask, uint8_t orbits)
{
	dl->items[dl->n++] = (struct scope_orbit){sx, (uint16_t)(sx + 1), (uint16_t)(sx & 0xFFF), (uint16_t)((sx + 2) & 0xFFF), mux, mask, orbits, 0, 0};
}

/* DAC8812 X size from an orbit's first SPI word */
static uint16_t spi_sx(const uint32_t *spi) { return (uint16_t)((spi[0] & 0x1FFFFFF) >> (25 - 18)); }

int main(void)
{
	const struct stream_cfg cfg = {48, 4, 0, 0, 0, 0, 0};
	struct stream s;
	uint32_t pins[16 * STREAM_PIN_WORDS], spi[16 * STREAM_SPI_WORDS];

	/* The fixed signals */
	stream_init(&s, &cfg, frame, NULL);
	scope_dl_begin(&lists[0], 0, 0);
	add(&lists[0], 1000, SCOPE_MUX_COS, 0xFF, 1);
	stream_fill(&s, pins, spi, 2);
	const uint32_t *o1 = pins + STREAM_PIN_WORDS;   /* orbit 1 shows item 0 */
	int sin_hi = 0, cos_hi = 0, sync = 0, ldac = 0;
	for (int i = 0; i < STREAM_STEPS; i++) {
		uint8_t b = pin(o1, i);
		sin_hi += !!(b & PIN_SIN);
		cos_hi += !!(b & PIN_COS);
		sync += !!(b & PIN_SYNC);
		ldac += !(b & PIN_LDAC);
		CHECK(!(b & 0x80), "bit 7 set at step %d", i);
	}
	CHECK(sin_hi == 32 && cos_hi == 32, "square waves: sin %d, cos %d steps high", sin_hi, cos_hi);
	CHECK((pin(o1, 0) & PIN_COS) && (pin(o1, 0) & PIN_SIN) && !(pin(o1, 16) & PIN_COS) && (pin(o1, 16) & PIN_SIN),
	      "cosine doesn't lead by 90 degrees");
	/* A tilted ellipse: the cosine square d steps further ahead, the rest as before; a line keeps it */
	for (int d = 0; d < SCOPE_PHASE_STEPS; d++) {
		struct stream_orbit t = {1000, 1000, 2048, 2048, (uint8_t)(SCOPE_MUX_COS | d << 2), 0xFF, 0};
		uint32_t tp[STREAM_PIN_WORDS];
		stream_orbit_pins(&s, &t, false, tp);
		for (int i = 0; i < STREAM_STEPS; i++) {
			bool want_cos = (i + 16 + d) % 64 < 32;
			CHECK(!!(pin(tp, i) & PIN_COS) == want_cos && (pin(tp, i) & ~(PIN_COS | PIN_BLANK)) == (pin(o1, i) & ~(PIN_COS | PIN_BLANK)),
			      "phase %d step %d", d, i);
		}
	}
		CHECK(sync == 4 && (pin(o1, 0) & PIN_SYNC), "SYNC %d steps", sync);
	CHECK(ldac == 2 && !(pin(o1, 0) & PIN_LDAC), "LDAC low %d steps", ldac);

	/* Lead: orbit 0 (dark, before the list) already sends item 0's DAC words */
	CHECK(spi_sx(spi) == 1000, "orbit 0 sends sx %u", spi_sx(spi));
	CHECK(spi[0] & SPI_WAIT && !(spi[1] & SPI_WAIT) && spi[0] & SPI_SIZE && !(spi[2] & SPI_SIZE), "SPI flags");
	for (int i = 0; i < STREAM_STEPS; i++) CHECK(!(pin(pins, i) & PIN_BLANK), "dark orbit lit at step %d", i);

	/* Blanking: octant o from step 48 + 8 o; the first 4 steps after a change dark */
	for (int i = 0; i < STREAM_STEPS; i++)
		CHECK(!!(pin(o1, i) & PIN_BLANK) == (i >= 4), "full circle after a change, step %d", i);
	for (int o = 0; o < 8; o++)
		for (int i = 0; i < STREAM_STEPS; i++)
			CHECK(stream_lit(&cfg, SCOPE_MUX_COS, (uint8_t)(1 << o), i) == (((i - 48 - 8 * o) % 64 + 64) % 64 < 8), "octant %d step %d", o, i);
	/* A line's window (scope.h): w steps each side of step 48 after octant 0 (270 degrees); the pins agree */
	for (int w = 1; w <= SCOPE_WIN_MAX; w++) {
		struct stream_orbit ln = {1000, 1000, 2048, 2048, SCOPE_MUX_SIN, (uint8_t)w, 0};
		uint32_t pw[STREAM_PIN_WORDS];
		stream_orbit_pins(&s, &ln, false, pw);
		for (int i = 0; i < STREAM_STEPS; i++) {
			int j = ((i - 48) % 64 + 64) % 64;
			bool lit = j >= 48 - w && j < 48 + w;
			CHECK(stream_lit(&cfg, SCOPE_MUX_SIN, (uint8_t)w, i) == lit, "window %d step %d", w, i);
			CHECK(!!(pin(pw, i) & PIN_BLANK) == lit, "window %d pins, step %d", w, i);
		}
	}
	CHECK(!stream_lit(&cfg, SCOPE_MUX_SIN, 0, 0) && stream_lit(&cfg, SCOPE_MUX_SIN, 0xFF, 0), "a line's mask 0 and 0xFF");

	/* SPI words: DAC8812 A1 A0 + 16 bits, MCP4922 control bits + 12 */
	struct stream_orbit t = {0xABCD, 0x1234, 0x0567, 0x0FED, 0, 0, 0};
	uint32_t w[4];
	stream_orbit_spi(&t, w);
	CHECK((w[0] >> 25 & 31) == 17 && (w[0] & 0x1FFFFFF) >> 7 == (1u << 16 | 0xABCD), "DAC8812 X word %08x", w[0]);
	CHECK((w[1] & 0x1FFFFFF) >> 7 == (2u << 16 | 0x1234), "DAC8812 Y word %08x", w[1]);
	CHECK((w[2] >> 25 & 31) == 15 && (w[2] & 0x1FFFFFF) >> 9 == (0x3000 | 0x567), "MCP4922 A word %08x", w[2]);
	CHECK((w[3] & 0x1FFFFFF) >> 9 == (0xB000 | 0xFED), "MCP4922 B word %08x", w[3]);

	/* Repeats, settling only after a change, the lead, a new list at the end of the old one */
	stream_init(&s, &cfg, frame, NULL);
	scope_dl_begin(&lists[0], 0, 0);
	add(&lists[0], 100, SCOPE_MUX_COS, 0xFF, 3);
	add(&lists[0], 200, SCOPE_MUX_SIN, 0xFF, 1);
	scope_dl_begin(&lists[1], 0, 0);
	add(&lists[1], 300, SCOPE_MUX_NSIN, 0xFF, 2);
	want = 0;
	stream_fill(&s, pins, spi, 1);            /* orbit 0: dark, sends 100 */
	want = 1;                                 /* published while list 0 runs */
	stream_fill(&s, pins + STREAM_PIN_WORDS, spi + STREAM_SPI_WORDS, 9);
	/* orbits: 0 dark | 1-3 item 100 | 4 item 200 | 5-6 item 300 | 7-8 300 again | 9 300 */
	static const uint16_t shown[10] = {0, 100, 100, 100, 200, 300, 300, 300, 300, 300};
	for (int k = 0; k < 9; k++) CHECK(spi_sx(spi + k * STREAM_SPI_WORDS) == shown[k + 1], "orbit %d sends %u, expected %u", k, spi_sx(spi + k * STREAM_SPI_WORDS), shown[k + 1]);
	for (int k = 1; k < 10; k++) {
		const uint32_t *o = pins + k * STREAM_PIN_WORDS;
		int changed = shown[k] != shown[k - 1];
		CHECK(!!(pin(o, 0) & PIN_BLANK) == !changed, "orbit %d: step 0 %s", k, changed ? "lit after a change" : "dark without a change");
		uint8_t mux = (uint8_t)((pin(o, 10) >> 5) & 3);
		uint8_t want_mux = shown[k] == 100 ? SCOPE_MUX_COS : shown[k] == 200 ? SCOPE_MUX_SIN : SCOPE_MUX_NSIN;
		CHECK(mux == want_mux, "orbit %d mux %u", k, mux);
	}

	/* No list: dark orbits, the DACs at zero size and centred */
	stream_init(&s, &cfg, frame, NULL);
	want = -1;
	stream_fill(&s, pins, spi, 3);
	for (int k = 0; k < 3; k++) {
		for (int i = 0; i < STREAM_STEPS; i++) CHECK(!(pin(pins + k * STREAM_PIN_WORDS, i) & PIN_BLANK), "no list: lit");
		CHECK(spi_sx(spi + k * STREAM_SPI_WORDS) == 0, "no list: size");
	}

	/* The Y/X trim: only circles and ellipses (mux COS), lines as they are */
	const struct stream_cfg trim = {48, 4, 32768, 16384, 0, 0, 0};
	stream_init(&s, &trim, frame, NULL);
	scope_dl_begin(&lists[0], 0, 0);
	add(&lists[0], 40000, SCOPE_MUX_COS, 0xFF, 1);
	add(&lists[0], 40000, SCOPE_MUX_SIN, 0xFF, 1);
	want = 0;
	stream_fill(&s, pins, spi, 2);
	CHECK(spi_sx(spi) == 40000 && (spi[1] & 0x1FFFFFF) >> 7 == (2u << 16 | 20000), "trimmed circle: Y word %08x", spi[1]);
	CHECK((spi[STREAM_SPI_WORDS + 1] & 0x1FFFFFF) >> 7 == (2u << 16 | 40001), "a line trimmed: Y word %08x", spi[STREAM_SPI_WORDS + 1]);
	/* The centres inverted for the circle generator's summers: the line's px 40000 & 0xFFF = 3136 */
	CHECK((spi[STREAM_SPI_WORDS + 2] & 0x1FFFFFF) >> 9 == (0x3000 | (4095 - 3136)), "position not inverted: X word %08x",
	      spi[STREAM_SPI_WORDS + 2]);
	struct stream_orbit big = {65535, 65535, 0, 0, SCOPE_MUX_COS, 0xFF, 0};
	const struct stream_cfg full = {48, 4, 32768, 32768, 65536, 65536, 0};
	stream_trim(&full, &big);
	CHECK(big.sx == 65535 && big.sy == 65535, "trim 1.0 changes the size: %u %u", big.sx, big.sy);
	/* SIZE below 1: every shape smaller, lines too */
	const struct stream_cfg sz = {48, 4, 0, 0, 65536 - 6554, 0, 0};   /* -10 % */
	struct stream_orbit ln = {20000, 10000, 1000, 3000, SCOPE_MUX_SIN, 0xFF, 0};
	stream_trim(&sz, &ln);
	CHECK(ln.sx == 17999 && ln.sy == 8999, "size -10 %%: %u %u", ln.sx, ln.sy);
	CHECK(ln.px == 3095 && ln.py == 1095, "size below 1 moved the centres (only inverted): %u %u", ln.px, ln.py);
	/* Above 1: the centres closer to the middle, the sizes kept (full scale stays) */
	const struct stream_cfg pz = {48, 4, 0, 0, 0, 32768, 0};   /* half way */
	struct stream_orbit far = {65535, 65535, 0, 4095, SCOPE_MUX_SIN, 0xFF, 0}, mid = {100, 100, 2047, 2048, SCOPE_MUX_SIN, 0xFF, 0};
	stream_trim(&pz, &far);
	stream_trim(&pz, &mid);
	CHECK(far.sx == 65535 && far.px == 3071 && far.py == 1024, "pos 0.5: %u at %u %u", far.sx, far.px, far.py);
	CHECK(mid.px == 2048 && mid.py == 2047, "pos 0.5, the middle: %u %u", mid.px, mid.py);

	/* A long jump (the position DAC slews 450 codes a step): a dark orbit at the
	 * new place first, then the shape whole; a short one as before */
	stream_init(&s, &cfg, frame, NULL);
	scope_dl_begin(&lists[0], 0, 0);
	lists[0].items[lists[0].n++] = (struct scope_orbit){5000, 5000, 2047, 4000, SCOPE_MUX_COS, 0xFF, 1, 0, 0};   /* 1953 from the middle */
	lists[0].items[lists[0].n++] = (struct scope_orbit){5000, 5000, 2047, 100, SCOPE_MUX_COS, 0xFF, 1, 0, 0};    /* 3900: long */
	lists[0].items[lists[0].n++] = (struct scope_orbit){5000, 5000, 2047, 300, SCOPE_MUX_COS, 0xFF, 1, 0, 0};
	want = 0;
	stream_fill(&s, pins, spi, 5);
	int lit[5];
	unsigned py[5];
	for (int k = 0; k < 5; k++) {
		lit[k] = 0;
		for (int i = 0; i < STREAM_STEPS; i++) lit[k] += !!(pin(pins + k * STREAM_PIN_WORDS, i) & PIN_BLANK);
		py[k] = (spi[k * STREAM_SPI_WORDS + 3] & 0x1FFFFFF) >> 9 & 0xFFF;   /* sent for orbit k + 1 */
	}
	/* 0: before the list; 1: item 0 (settled 4); 2: dark at item 1's place; 3: item 1 whole; 4: item 2 (short jump, settled 4) */
	CHECK(lit[0] == 0 && lit[1] == 60 && lit[2] == 0 && lit[3] == 64 && lit[4] == 60, "long jump: lit %d %d %d %d %d", lit[0],
	      lit[1], lit[2], lit[3], lit[4]);
	CHECK(py[0] == 95 && py[1] == 3995 && py[2] == 3995 && py[3] == 3795, "long jump: y %u %u %u %u", py[0], py[1], py[2], py[3]);

	/* Every: a shape lit on one pass of the list in every is left out on the
	 * others (staggered by its place); the rest on every pass */
	stream_init(&s, &cfg, frame, NULL);
	scope_dl_begin(&lists[0], 0, 0);
	add(&lists[0], 1000, SCOPE_MUX_COS, 0xFF, 1);
	add(&lists[0], 1001, SCOPE_MUX_COS, 0xFF, 1);
	lists[0].items[1].every = 2;
	add(&lists[0], 1002, SCOPE_MUX_COS, 0xFF, 2);
	lists[0].items[2].every = 3;
	want = 0;
	enum { EV_ORBITS = 64 };
	static uint32_t ev_pins[EV_ORBITS * STREAM_PIN_WORDS], ev_spi[EV_ORBITS * STREAM_SPI_WORDS];
	stream_fill(&s, ev_pins, ev_spi, EV_ORBITS);
	int seen[3] = {0};
	for (int k = 0; k < EV_ORBITS - 1; k++) {   /* orbit k sends the words of orbit k + 1 */
		int i = spi_sx(ev_spi + k * STREAM_SPI_WORDS) - 1000;
		if (i >= 0 && i < 3) seen[i]++;
	}
	/* Passes: item 0 always (1 orbit), item 1 on every 2nd (1), item 2 on every 3rd (2 orbits) */
	CHECK(seen[0] > 0 && seen[1] * 2 > seen[0] * 1 - 3 && seen[1] * 2 < seen[0] + 3 && seen[2] * 3 > seen[0] * 2 - 4 &&
	              seen[2] * 3 < seen[0] * 2 + 4,
	      "every: orbits %d %d %d", seen[0], seen[1], seen[2]);
	/* Everything left out on a pass: dark orbits, no hang */
	scope_dl_begin(&lists[0], 0, 0);
	add(&lists[0], 1000, SCOPE_MUX_COS, 0xFF, 1);
	lists[0].items[0].every = 200;
	stream_init(&s, &cfg, frame, NULL);
	stream_fill(&s, pins, spi, 4);

	/* The cosine phase's sixteenths: dithered between the two steps around it, from orbit to orbit,
	 * averaging the phase; the centre's code unchanged by the phase bits */
	for (unsigned p = 0; p < SCOPE_PHASE_UNITS; p += 37) {
		scope_dl_begin(&lists[0], 0, 0);
		add(&lists[0], 1000, SCOPE_MUX_COS, 0xFF, 16);
		scope_orbit_set_phase(&lists[0].items[0], p);
		CHECK(scope_orbit_phase(&lists[0].items[0]) == p && SCOPE_POS(lists[0].items[0].py) == 1002, "phase %u stored", p);
		want = 0;
		stream_init(&s, &cfg, frame, NULL);
		enum { PH_ORBITS = 48 };
		static uint32_t ph_pins[PH_ORBITS * STREAM_PIN_WORDS], ph_spi[PH_ORBITS * STREAM_SPI_WORDS];
		stream_fill(&s, ph_pins, ph_spi, PH_ORBITS);
		int sum = 0, lo = 99, hi = -1;
		for (int k = 1; k < PH_ORBITS; k++) {   /* orbit 0 is dark, before the list */
			const uint32_t *o = ph_pins + k * STREAM_PIN_WORDS;
			int d = -1;   /* the step the cosine square rises at, less the usual 48 */
			for (int i = 0; i < STREAM_STEPS; i++)
				if ((pin(o, i) & PIN_COS) && !(pin(o, (i + 63) % 64) & PIN_COS)) d = ((48 - i) % 64 + 64) % 64;
			int c = (int)(p / SCOPE_PHASE_SUB);
			if (d < c) d += 64;   /* around the wrap */
			sum += d;
			if (d < lo) lo = d;
			if (d > hi) hi = d;
			uint32_t w = ph_spi[k * STREAM_SPI_WORDS + 3];   /* MCP4922 Y: 16 bits left-aligned at bit 24 */
			CHECK((w >> 9 & 0xFFF) == 4095 - 1002, "phase %u: the centre's code %u", p, (unsigned)(w >> 9 & 0xFFF));
		}
		float avg = (float)sum / (float)(PH_ORBITS - 1), wantf = (float)p / (float)SCOPE_PHASE_SUB;
		CHECK(fabsf(avg - wantf) < 0.06f && hi - lo <= 1, "phase %u: steps %d..%d, average %.3f, want %.3f", p, lo, hi, (double)avg,
		      (double)wantf);
	}

	/* A spiral: the loads at the zero crossings, each changing the axis that crosses zero */
	{
		int st[4];
		unsigned xa;
		stream_spiral_ldac(&cfg, st, &xa);   /* leftmost at 48: X crosses zero at 0 (top) and 32 */
		CHECK(st[0] == 0 && st[1] == 16 && st[2] == 32 && st[3] == 48 && xa == 0x5, "spiral loads %d %d %d %d, X %x", st[0], st[1],
		      st[2], st[3], xa);
		struct stream_cfg c53 = cfg;
		c53.blank_phase = 53;   /* the HM 412's PHASE */
		stream_spiral_ldac(&c53, st, &xa);
		CHECK(st[0] == 5 && st[3] == 53 && xa == 0x5, "spiral loads at PHASE 53: %d .. %d, X %x", st[0], st[3], xa);
		c53.quarter_shift = -6;   /* before step 0: the first load is the left one (Y) */
		stream_spiral_ldac(&c53, st, &xa);
		CHECK(st[0] == 15 && xa == 0xA, "spiral loads shifted: first %d, X %x", st[0], xa);
	}
	scope_dl_begin(&lists[0], 0, 0);
	scope_spiral(&lists[0], 0, 0, 0.1f, 0.7f, 3);
	scope_line(&lists[0], -0.5f, 0, 0.5f, 0);
	CHECK(lists[0].n == 5 && (lists[0].items[0].px & SCOPE_POS_SPIRAL) && (lists[0].items[2].px & SCOPE_POS_SPIRAL) &&
	              !(lists[0].items[3].px & SCOPE_POS_SPIRAL) && lists[0].items[3].mask == 0 && SCOPE_POS(lists[0].items[0].px) == 2048,
	      "scope_spiral: %d items", lists[0].n);
	{
		uint16_t code[4];
		for (int k = 0; k < 4; k++) code[k] = lists[0].items[k].sx;
		want = 0;
		stream_init(&s, &cfg, frame, NULL);
		stream_fill(&s, pins, spi, 6);
		for (int k = 1; k <= 4; k++) {   /* orbit k shows item k - 1 */
			const uint32_t *o = pins + k * STREAM_PIN_WORDS;
			for (int i = 0; i < STREAM_STEPS; i++) {
				bool spiral = k <= 3, low = !(pin(o, i) & PIN_LDAC);
				bool want_low = spiral ? i % 16 < 2 : i < 2;
				CHECK(low == want_low, "spiral orbit %d step %d: LDAC %s", k, i, low ? "low" : "high");
			}
			if (k == 1) CHECK(!(pin(o, 3) & PIN_BLANK) && (pin(o, 4) & PIN_BLANK), "spiral's first orbit: settle dark, then lit");
			if (k == 2) CHECK(pin(o, 0) & PIN_BLANK, "spiral's second orbit: lit from step 0");
		}
		for (int k = 1; k <= 3; k++) {   /* the words sent during spiral orbit k: loads 1..3, then the next orbit's first */
			const uint32_t *w = spi + k * STREAM_SPI_WORDS;
			int a = code[k - 1], b = code[k];
			for (int j = 0; j < 4; j++) {
				bool x = j % 2 == 1;   /* load j + 1: Y, X, Y, then the next orbit's first, X */
				int v = j < 3 ? a + (b - a) * (j + 1) / 4 : b;
				uint32_t want_w = stream_spi_word(true, true, 18, (x ? 1u : 2u) << 16 | (uint32_t)v);
				if (k == 3 && j == 3) want_w = w[2] & ~SPI_WAIT;   /* before the end: the last again, at once */
				CHECK(w[j] == want_w, "spiral orbit %d word %d: %08x, expected %08x", k, j, w[j], want_w);
			}
		}
		/* Before the spiral: its first orbit's sizes and centre, as for any shape */
		CHECK(spi_sx(spi) == code[0], "before the spiral: sx %u", spi_sx(spi));
	}

	/* dlist: thin sets every for shapes under one orbit, none without it */
	scope_dl_begin(&lists[1], 0, 0);
	scope_line(&lists[1], 0, 0, 0.05f, 0);   /* path 0.1: 0.22 of an orbit */
	lists[1].thin = 3;
	scope_line(&lists[1], 0, 0, 0.05f, 0);
	scope_line(&lists[1], 0, 0, 0.09f, 0);   /* 0.4: every 2nd */
	scope_line(&lists[1], 0, 0, 0.5f, 0);    /* 2.2 orbits */
	CHECK(lists[1].items[0].every == 1 && lists[1].items[1].every == 3 && lists[1].items[2].every == 2 &&
	              lists[1].items[3].every == 1 && lists[1].items[3].orbits == 2,
	      "thin: every %u %u %u %u", lists[1].items[0].every, lists[1].items[1].every, lists[1].items[2].every,
	      lists[1].items[3].every);
	scope_dl_begin(&lists[1], 0, 0);
	CHECK(lists[1].thin == 0 && lists[1].text_thin == SCOPE_TEXT_THIN, "scope_dl_begin: thin %d, text_thin %d", lists[1].thin,
	      lists[1].text_thin);
	/* Text: its short strokes on fewer passes, by default; thin back as it was after it */
	scope_text(&lists[1], "I.", 0, 0, 0.06f);
	int short_ones = 0;
	for (int i = 0; i < lists[1].n; i++) short_ones += lists[1].items[i].every > 1;
	CHECK(short_ones == lists[1].n && lists[1].thin == 0, "small text: %d of %d shapes with every, thin %d", short_ones,
	      lists[1].n, lists[1].thin);
	scope_dl_thin_limit(&lists[1], SCOPE_THIN_MAX_ORBITS);
	CHECK(lists[1].items[0].every > 1, "a short list lost every");
	scope_dl_fill(&lists[1], SCOPE_THIN_MAX_ORBITS + 1);
	scope_dl_thin_limit(&lists[1], SCOPE_THIN_MAX_ORBITS);
	CHECK(lists[1].items[0].every == 1, "a long list kept every");

	/* scope_dl_window: the lit part is still the stroke, window x orbits = 32 len / LREF */
	for (int k = 0; k < 6; k++) {
		static const float lens[] = {0.02f, 0.05f, 0.1f, 0.2f, 0.45f, 1.2f};
		float len = lens[k];
		scope_dl_begin(&lists[1], 0, 0);
		scope_line(&lists[1], -len / 2 * 0.6f, -len / 2 * 0.8f, len / 2 * 0.6f, len / 2 * 0.8f);
		float cx, cy, rx0, ry0, rx, ry;
		scope_orbit_shape(&lists[1], &lists[1].items[0], &cx, &cy, &rx0, &ry0);
		scope_dl_window(&lists[1], 0, 5);
		const struct scope_orbit *o = &lists[1].items[0];
		scope_orbit_shape(&lists[1], o, &cx, &cy, &rx, &ry);
		float shown = 2.0f * hypotf(rx, ry) * sinf((float)o->mask * 3.14159265f / 32.0f);
		float want = 32.0f * len / SCOPE_LREF, got = (float)(o->mask * o->orbits);
		CHECK(o->mask >= 1 && o->mask <= SCOPE_WIN_MAX && fabsf(shown - 2.0f * hypotf(rx0, ry0)) < 0.004f,
		      "window %.2f: mask %d, lit %.4f of %.4f", (double)len, o->mask, (double)shown, (double)(2.0f * hypotf(rx0, ry0)));
		CHECK(want < 1.0f ? o->mask == 1 && o->orbits == 1 && o->every > 1 : fabsf(got / want - 1.0f) < 0.35f,
		      "window %.2f: %d x %d orbits for %.1f, every %d", (double)len, o->mask, o->orbits, (double)want, o->every);
		printf("window %.2f: w %d x %d orbits (want %.1f), every %d\n", (double)len, o->mask, o->orbits, (double)want, o->every);
	}

	/* scope_dl_window_short: one orbit as before, never brighter than a long line; from one orbit's worth on whole */
	for (int k = 0; k < 6; k++) {
		static const float lens[] = {0.02f, 0.05f, 0.1f, 0.2f, 0.23f, 1.2f};
		float cx, cy, rx0, ry0, rx, ry;
		scope_dl_begin(&lists[1], 0, 0);
		scope_line(&lists[1], -1.0f, 0.0f, 1.0f, 0.0f);   /* before from: stays */
		scope_line(&lists[1], -lens[k] * 0.3f, -lens[k] * 0.4f, lens[k] * 0.3f, lens[k] * 0.4f);
		const struct scope_orbit was = lists[1].items[1], *o = &lists[1].items[1];
		scope_orbit_shape(&lists[1], o, &cx, &cy, &rx0, &ry0);
		scope_dl_window_short(&lists[1], 1);
		CHECK(lists[1].items[0].mask == 0xFF && lists[1].n == 2 && o->orbits == was.orbits, "window_short %.2f: the list changed", (double)lens[k]);
		if (lens[k] * 2.0f >= SCOPE_LREF) {
			CHECK(!memcmp(o, &was, sizeof was), "window_short %.2f: a long line changed", (double)lens[k]);
			continue;
		}
		scope_orbit_shape(&lists[1], o, &cx, &cy, &rx, &ry);
		const float shown = hypotf(rx, ry) * sinf((float)o->mask * 3.14159265f / 32.0f), want = 32.0f * lens[k] / SCOPE_LREF;
		CHECK(o->mask >= 1 && o->mask <= SCOPE_WIN_MAX && fabsf(shown - hypotf(rx0, ry0)) < 0.002f && fabsf((float)o->mask - want) <= 0.51f,
		      "window_short %.2f: mask %d for %.1f, lit %.4f of %.4f", (double)lens[k], o->mask, (double)want, (double)shown, (double)hypotf(rx0, ry0));
	}

	printf("%s\n", fails ? "stream: FAILED" : "stream: all checks passed");
	return fails != 0;
}
