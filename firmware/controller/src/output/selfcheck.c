/*
 * Self-check without the circle generator: PIO1 records the controller's own
 * pins (GP2..GP19) like a logic analyser while a test list of eight different
 * shapes runs, then the recording is decoded and compared with what stream.c
 * meant to send: every step's pin byte (square waves, SYNC, LDAC, blanking,
 * mux), each orbit's length, and the four SPI words after each LDAC pulse,
 * which must be the next orbit's DAC values. The orbits come from stream.c
 * itself, with the dark one it puts before a long jump (from the last test
 * shape back to the first).
 */
#include "selfcheck.h"

#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "beam.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "pico/time.h"

#define SAMPLE_DIV 4                        /* 150 MHz / 4 = 37.5 MHz */
#define NSAMPLES   4000                     /* a bit over three orbits */
#define TESTN      8
#define SEQ_MAX    (2 * TESTN)              /* the test list as sent: each perhaps after a dark orbit */

/* Sample bits: GP(2 + i) */
enum { B_LDAC = 3, B_CS_POS = 14, B_CS_SIZE = 15, B_SCK = 16, B_MOSI = 17 };

/* The recording: in a picture list that is neither shown nor waiting, while the check runs */
static uint32_t *samples;
_Static_assert(NSAMPLES * sizeof *samples <= sizeof ((struct scope_dl *)0)->items, "room in a list");

static void test_orbit(int i, struct stream_orbit *o)
{
	static const uint8_t masks[TESTN] = {0x81, 0x42, 0x24, 0x18, 0xF0, 0x0F, 0xAA, 0x55};

	o->sx = (uint16_t)(0x1234 + i * 0x0F0F);
	o->sy = (uint16_t)(0xFEDC - i * 0x1111);
	o->px = (uint16_t)(0x123 + i * 0x111);
	o->py = (uint16_t)(0xFED - i * 0x101);
	o->mux = (uint8_t)(i & 3);
	o->mask = masks[i];
}

static const struct scope_dl *again(void *list) { return list; }

static bool same_place(const struct stream_orbit *a, const struct stream_orbit *b)
{
	return a->sx == b->sx && a->sy == b->sy && a->px == b->px && a->py == b->py && a->mux == b->mux;
}

/* One round of the test list as the stream sends it, trimmed (@cal), from the
 * first shape on; moves[i]: the orbit isn't where the one before was, so the
 * settle time is dark. The number of orbits, 0 if there are too many */
static int sent(const struct stream_cfg *cfg, struct scope_dl *dl, struct stream_orbit *seq, bool *moves)
{
	struct stream s;
	uint32_t pins[STREAM_PIN_WORDS], spi[STREAM_SPI_WORDS];
	int n = 0;

	stream_init(&s, cfg, again, dl);
	for (int i = 0; i < 2 * SEQ_MAX && (i < TESTN || s.cur.mask != dl->items[0].mask); i++) stream_fill(&s, pins, spi, 1);
	do {
		if (n == SEQ_MAX) return 0;
		moves[n] = !same_place(&s.cur, &s.shown);
		seq[n++] = s.cur;
		stream_fill(&s, pins, spi, 1);
	} while (s.cur.mask != dl->items[0].mask);
	return n;
}

static bool capture(void)
{
	PIO p = pio1;
	if (!pio_can_add_program(p, &capture_program)) {
		printf("selfcheck: no room on PIO1\n");
		return false;
	}
	uint sm = (uint)pio_claim_unused_sm(p, true), off = pio_add_program(p, &capture_program);
	int ch = dma_claim_unused_channel(true);
	dma_channel_config c = dma_channel_get_default_config(ch);
	bool ok;

	capture_program_init(p, sm, off, PIN_ORBIT_BASE, (float)SAMPLE_DIV);
	channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
	channel_config_set_read_increment(&c, false);
	channel_config_set_write_increment(&c, true);
	channel_config_set_dreq(&c, pio_get_dreq(p, sm, false));
	dma_channel_configure(ch, &c, samples, &p->rxf[sm], NSAMPLES, true);
	pio_sm_set_enabled(p, sm, true);

	absolute_time_t until = make_timeout_time_ms(50);
	while (dma_channel_is_busy(ch) && !time_reached(until)) tight_loop_contents();
	ok = !dma_channel_is_busy(ch);
	if (!ok) dma_channel_abort(ch);
	pio_sm_set_enabled(p, sm, false);
	pio_remove_program(p, &capture_program, off);
	pio_sm_unclaim(p, sm);
	dma_channel_unclaim(ch);
	return ok;
}

static inline int bit(uint32_t s, int b) { return s >> b & 1; }

/* The SPI words in samples [from, to) */
struct word { int chip_size, nbits; uint32_t value; int end; };

static int decode_spi(int from, int to, struct word *w, int max)
{
	int n = 0, inword = 0;
	struct word cur = {0};

	for (int i = from + 1; i < to; i++) {
		uint32_t a = samples[i - 1], s = samples[i];
		int sel = !bit(s, B_CS_POS) || !bit(s, B_CS_SIZE);

		if (!inword && sel) {
			inword = 1;
			cur = (struct word){!bit(s, B_CS_SIZE), 0, 0, 0};
		}
		if (inword && sel && !bit(a, B_SCK) && bit(s, B_SCK)) {
			cur.value = cur.value << 1 | (uint32_t)bit(s, B_MOSI);
			cur.nbits++;
		}
		if (inword && !sel) {
			inword = 0;
			cur.end = i;
			if (n < max) w[n++] = cur;
		}
	}
	return n;
}

void selfcheck_run(const struct stream_cfg *cfg)
{
	struct scope_dl *dl = beam_frame_begin();
	struct stream_orbit seq[SEQ_MAX];
	bool moves[SEQ_MAX];
	struct stream ref;
	int errors = 0;

	/* The test list: eight orbits, each shown once */
	scope_dl_begin(dl, 0, 0);
	for (int i = 0; i < TESTN; i++) {
		struct stream_orbit t;
		test_orbit(i, &t);
		dl->items[i] = (struct scope_orbit){t.sx, t.sy, t.px, t.py, t.mux, t.mask, 1, 0, 0};
	}
	dl->n = TESTN;
	int nseq = sent(cfg, dl, seq, moves);
	beam_frame_publish(dl);
	if (!nseq) {
		printf("selfcheck: the test list takes too many orbits\n");
		return;
	}
	sleep_ms(100);   /* the list before ends, the test list runs */
	samples = (uint32_t *)(void *)beam_frame_begin()->items;   /* ours until the next frame is drawn */

	stream_init(&ref, cfg, NULL, NULL);
	if (!capture()) {
		printf("selfcheck: no LDAC pulse on GP5: the output doesn't run\n");
		return;
	}

	/* Orbit starts: LDAC falling edges (the recording starts at one) */
	int start[8], ns = 0;
	start[ns++] = 0;
	for (int i = 1; i < NSAMPLES && ns < 8; i++)
		if (bit(samples[i - 1], B_LDAC) && !bit(samples[i], B_LDAC)) start[ns++] = i;
	if (ns < 4) {
		printf("selfcheck: only %d orbit starts in %d samples\n", ns, NSAMPLES);
		return;
	}

	float spo = (float)clock_get_hz(clk_sys) / SAMPLE_DIV / SCOPE_ORBIT_HZ;   /* samples per orbit: 1200 */
	int idx[8];
	for (int k = 0; k + 1 < ns; k++) {
		int len = start[k + 1] - start[k];
		float sps = len / (float)STREAM_STEPS;
		uint8_t seen[STREAM_STEPS];

		if (len < spo - 2 || len > spo + 2) {
			printf("orbit %d: %d samples, expected %d\n", k, len, (int)spo);
			errors++;
		}
		for (int s = 0; s < STREAM_STEPS; s++) seen[s] = (uint8_t)(samples[start[k] + (int)((s + 0.5f) * sps)] & 0x7F);

		/* Which orbit of the list as sent: the octants lit at each octant's last step
		 * (two dark ones look the same: rather the one that is due) */
		uint8_t mask = 0;
		for (int o = 0; o < 8; o++)
			if (seen[(cfg->blank_phase + o * 8 + 7) % STREAM_STEPS] & PIN_BLANK) mask |= (uint8_t)(1 << o);
		idx[k] = -1;
		for (int i = 0; i < nseq; i++)
			if (seq[i].mask == mask && (idx[k] < 0 || (k && idx[k - 1] >= 0 && i == (idx[k - 1] + 1) % nseq))) idx[k] = i;
		if (idx[k] < 0) {
			printf("orbit %d: octants %02x belong to no orbit of the test list\n", k, mask);
			errors++;
			continue;
		}

		/* Every step's pins */
		uint32_t pins[STREAM_PIN_WORDS];
		stream_orbit_pins(&ref, &seq[idx[k]], moves[idx[k]], pins);
		int bad = 0;
		for (int s = 0; s < STREAM_STEPS; s++) {
			uint8_t want = (uint8_t)(pins[s / 4] >> (8 * (s % 4)) & 0x7F);
			if (seen[s] != want) {
				if (!bad) printf("orbit %d (test %d) step %d: pins %02x, expected %02x\n", k, idx[k], s, seen[s], want);
				bad++;
			}
		}
		if (bad) errors++;

		/* The SPI words: the next orbit's DAC values */
		struct word w[8];
		uint32_t spi[STREAM_SPI_WORDS];
		int nw = decode_spi(start[k], start[k + 1], w, 8);
		stream_orbit_spi(&seq[(idx[k] + 1) % nseq], spi);
		if (nw != STREAM_SPI_WORDS) {
			printf("orbit %d: %d SPI words, expected %d\n", k, nw, STREAM_SPI_WORDS);
			errors++;
			continue;
		}
		for (int j = 0; j < nw; j++) {
			int nbits = (int)(spi[j] >> 25 & 31) + 1;
			uint32_t value = (spi[j] & 0x1FFFFFF) >> (25 - nbits);
			int size = !!(spi[j] & SPI_SIZE);
			if (w[j].chip_size != size || w[j].nbits != nbits || w[j].value != value) {
				printf("orbit %d word %d: %s %d bits %05lx, expected %s %d bits %05lx\n", k, j,
				       w[j].chip_size ? "SIZE" : "POS", w[j].nbits, (unsigned long)w[j].value,
				       size ? "SIZE" : "POS", nbits, (unsigned long)value);
				errors++;
			}
		}
		if (k == 0)   /* in ns: printf has no float without double */
			printf("selfcheck: orbit %d ns, SPI done %d ns after the orbit starts\n",
			       (int)(len * 32000.0f / spo), (int)((w[nw - 1].end - start[k]) * 32000.0f / spo));
	}
	for (int k = 0; k + 2 < ns; k++)
		if (idx[k] >= 0 && idx[k + 1] >= 0 && idx[k + 1] != (idx[k] + 1) % nseq) {
			printf("orbit %d shows test %d after test %d\n", k + 1, idx[k + 1], idx[k]);
			errors++;
		}
	printf("selfcheck: %d orbits checked, %s\n", ns - 1, errors ? "ERRORS" : "all as sent");
}
