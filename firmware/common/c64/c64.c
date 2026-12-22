/*
 * Minimal C64 environment for PSID/RSID playback. See c64.h.
 */
#include "c64.h"
#include "cpu6502.h"

#include <string.h>

#define INIT_BUDGET 4000000u /* cycles, for a PSID init */
#define PLAY_BUDGET 200000u  /* about ten frames: anything longer is stuck */

#define PAL_HZ   985248u
#define NTSC_HZ  1022727u

/*
 * MODE_CALL: PSID with a play address. Init and play are called like
 * subroutines, with interrupts off; time jumps a period between calls.
 * MODE_REALTIME: RSID, or PSID with play address 0. The machine runs without
 * pause, init as its main program, interrupts from the CIA timers and the
 * VIC raster compare, NMIs from CIA 2. c64_play() runs one frame's worth.
 */
enum play_mode { MODE_CALL, MODE_REALTIME };

#define CLK cpu.cycles /* the machine's clock, in tune cycles; wraps after an hour */

#ifdef C64_PAGED
/*
 * RAM in 256-byte pages from the platform's allocator, taken when a tune
 * first writes something other than 0 to a page. A page never written reads
 * 0, as the flat RAM after a reset. Most tunes touch 3 to 10 KB.
 */
static uint8_t *page[256];
static uint8_t *(*page_alloc)(void);
static void (*page_free)(uint8_t *);
static int pages_used;
static bool pages_short;   /* a write found no page: the tune runs on with it missing */

static inline uint8_t ram_rd(uint16_t a)
{
	const uint8_t *p = page[a >> 8];

	return p ? p[a & 0xff] : 0;
}

static uint8_t *page_for(uint16_t a)
{
	uint8_t *p = page[a >> 8];

	if (!p) {
		p = page_alloc ? page_alloc() : NULL;
		if (!p) {
			pages_short = true;
			return NULL;
		}
		memset(p, 0, 256);
		page[a >> 8] = p;
		pages_used++;
	}
	return p;
}

/* A write; false if it changed nothing */
static inline bool ram_wr(uint16_t a, uint8_t v)
{
	uint8_t *p = page[a >> 8];

	if (!p) {
		if (!v || !(p = page_for(a))) {
			return false;
		}
	}
	if (p[a & 0xff] == v) {
		return false;
	}
	p[a & 0xff] = v;
	return true;
}

void c64_set_pager(uint8_t *(*alloc)(void), void (*release)(uint8_t *))
{
	page_alloc = alloc;
	page_free = release;
}

int c64_pages_used(void)
{
	return pages_used;
}

bool c64_pages_short(void)
{
	return pages_short;
}

static void ram_clear(void)
{
	for (int i = 0; i < 256; i++) {
		if (page[i] && page_free) {
			page_free(page[i]);
		}
		page[i] = NULL;
	}
	pages_used = 0;
	pages_short = false;
}
#else
static uint8_t ram[0x10000];

static inline uint8_t ram_rd(uint16_t a) { return ram[a]; }

static inline bool ram_wr(uint16_t a, uint8_t v)
{
	if (ram[a] == v) {
		return false;
	}
	ram[a] = v;
	return true;
}

static void ram_clear(void) { memset(ram, 0, sizeof(ram)); }
#endif
/* Stub KERNAL: pages $EA, $FE and $FF hold code, everything else reads RTS */
static uint8_t rom_ea[256], rom_fe[256], rom_ff[256];
static struct cpu6502 cpu;

static uint32_t clock_hz, cycles_per_line, lines, frame_cycles;
static uint32_t period;
static uint32_t out_base; /* sid_out() cycles count from here */
static enum play_mode mode;
static uint16_t play_addr;

struct cia_timer {
	uint16_t latch, value; /* value: the counter while stopped */
	bool running, oneshot;
	bool chained;          /* timer B counting timer A underflows */
	uint32_t next;         /* while running and not chained: CLK of the next underflow */
};

struct cia {
	struct cia_timer t[2];
	uint8_t flags, mask, cr[2];
};

static struct cia cia1, cia2;
static uint8_t vic_d011, vic_d012, vic_flags, vic_mask;
static uint32_t raster_next;
static uint32_t next_event;
static bool irq_line, nmi_level, nmi_pending;

#ifdef C64_GAME
static bool game;
static uint8_t vic_reg[0x30];
static uint8_t cia1_pra, cia1_ddra, cia2_pra;
static uint8_t joy;             /* pressed: 1 */
static bool joy_1;              /* it is in port 1, not 2 */
static uint8_t colour_ram[0x400]; /* $D800 */
static void (*on_line)(int line);
static uint32_t beam_next;      /* the beam's next stop: a line's start, or its 12th cycle */
static int beam_line;
static bool beam_mid;
static uint8_t spr_on, spr_row[8];  /* being drawn, and which of its rows (doubled height: half rows) */
static uint8_t spr_hit;         /* $D01E */
static uint8_t keys[8];         /* the keyboard's columns: which keys are down, bit = row */
static bool ground;             /* sprites touching the background are looked for */
static uint8_t spr_ground;      /* $D01F */
#endif

static uint8_t sid_regs[32];

/*
 * Reading a write-only SID register gives the last byte written to the SID,
 * which fades after a while (about 7400 cycles on the 6581). Players rely on
 * it: Hysteria starts its notes with STA $D404 then INC $D404. The emulator
 * keeps that byte itself; nothing is read from a real chip.
 */
#define SID_BUS_TTL 0x1d00
static uint8_t sid_bus;
static uint32_t sid_bus_at;
static uint16_t freq_out[3];

/*
 * Voice 3's oscillator, run in emulation time, for reads of OSC3 ($D41B).
 * Players use it as a timer or a random source: a speech routine that waits
 * for OSC3 to change before each sample, for example. The real SID can't be
 * read back (the board is write-only), and in the simulator its SID runs
 * behind the emulation, so the value must come from here, at the cycle of
 * the read.
 */
static uint32_t osc3_acc;   /* 24-bit phase accumulator */
static uint32_t osc3_lfsr;  /* 23-bit noise shift register */
static uint32_t osc3_clk;   /* CLK it was last brought up to */

static void osc3_advance(void)
{
	uint32_t dt = CLK - osc3_clk;

	osc3_clk = CLK;
	if (sid_regs[18] & 0x08) { /* test bit: held at zero */
		osc3_acc = 0;
		return;
	}
	uint64_t f = sid_regs[14] | (sid_regs[15] << 8);
	uint64_t n = osc3_acc + f * dt;
	/* noise steps on each rising edge of bit 19; more than 32 is noise anyway */
	uint64_t edges = ((n + 0x80000) >> 20) - ((osc3_acc + 0x80000) >> 20);

	for (uint32_t i = 0; i < edges && i < 32; i++) {
		osc3_lfsr = ((osc3_lfsr << 1) & 0x7fffff) | (((osc3_lfsr >> 22) ^ (osc3_lfsr >> 17)) & 1);
	}
	osc3_acc = n & 0xffffff;
}

static uint8_t osc3_read(void)
{
	uint8_t c = sid_regs[18], w = 0xff;

	osc3_advance();
	uint32_t a = osc3_acc, l = osc3_lfsr;

	if (!(c & 0xf0)) {
		return 0;
	}
	if (c & 0x10) { /* triangle (ring modulation ignored) */
		w &= ((a & 0x800000) ? ~a : a) >> 15;
	}
	if (c & 0x20) { /* sawtooth */
		w &= a >> 16;
	}
	if (c & 0x40) { /* pulse */
		uint32_t pw = sid_regs[16] | ((sid_regs[17] & 15) << 8);

		w &= (a >> 12) >= pw ? 0xff : 0;
	}
	if (c & 0x80) { /* noise: bits 22, 20, 16, 13, 11, 7, 4, 2 of the register */
		w &= ((l >> 15) & 0x80) | ((l >> 14) & 0x40) | ((l >> 11) & 0x20) | ((l >> 9) & 0x10) |
		     ((l >> 8) & 0x08) | ((l >> 5) & 0x04) | ((l >> 3) & 0x02) | ((l >> 2) & 0x01);
	}
	return w;
}

/* --------------------------------------------------------------- parse */

static uint16_t be16(const uint8_t *p)
{
	return (p[0] << 8) | p[1];
}

static void copy_str(char *dst, const uint8_t *src)
{
	memcpy(dst, src, 32);
	dst[32] = 0;
}

int sid_parse(const uint8_t *buf, size_t hdr_len, size_t len, struct sid_tune *t)
{
	size_t off;

	memset(t, 0, sizeof(*t));
	if (len < 0x76 || hdr_len < 0x76) {
		return -1;
	}
	if (memcmp(buf, "PSID", 4) == 0) {
		t->rsid = false;
	} else if (memcmp(buf, "RSID", 4) == 0) {
		t->rsid = true;
	} else {
		return -2;
	}
	t->version = be16(buf + 4);
	if (t->version < 1 || t->version > 4) {
		return -3;
	}
	off = be16(buf + 6);
	if ((off != 0x76 && off != 0x7c) || off > len) {
		return -4;
	}
	t->load = be16(buf + 8);
	t->init = be16(buf + 0x0a);
	t->play = be16(buf + 0x0c);
	t->songs = be16(buf + 0x0e);
	t->start_song = be16(buf + 0x10);
	t->speed = ((uint32_t)be16(buf + 0x12) << 16) | be16(buf + 0x14);
	copy_str(t->name, buf + 0x16);
	copy_str(t->author, buf + 0x36);
	copy_str(t->released, buf + 0x56);
	if (hdr_len < off + 2) {
		return -1;
	}
	if (t->version >= 2 && off >= 0x78) {
		t->flags = be16(buf + 0x76);
	}

	size_t dlen = len - off;

	if (t->load == 0) {
		if (dlen < 2) {
			return -4;
		}
		t->load = buf[off] | (buf[off + 1] << 8);
		off += 2;
		dlen -= 2;
	}
	if (dlen == 0) {
		return -4;
	}
	if (t->load + dlen > 0x10000) {
		dlen = 0x10000 - t->load;
	}
	t->data_offset = off;
	t->data_len = dlen;

	if (t->flags & 0x01) {
		return -6; /* Compute!'s Sidplayer MUS data */
	}
	if (t->init == 0) {
		if (t->rsid) {
			return -5; /* BASIC program */
		}
		t->init = t->load;
	}
	if (t->songs == 0) {
		t->songs = 1;
	}
	if (t->songs > 256) {
		t->songs = 256;
	}
	if (t->start_song == 0 || t->start_song > t->songs) {
		t->start_song = 1;
	}
	return 0;
}

const char *sid_strerror(int err)
{
	switch (err) {
	case -1: return "file too short";
	case -2: return "not a PSID/RSID file";
	case -3: return "unknown version";
	case -4: return "bad data offset";
	case -5: return "RSID with BASIC, not supported";
	case -6: return "MUS data, not supported";
	default: return "error";
	}
}

/* ------------------------------------------------------------- SID out */

static void emit(uint8_t reg, uint8_t val)
{
	sid_out(reg, val, CLK - out_base);
}

/*
 * Frequency registers are rescaled from the tune clock to our PHI2. With
 * C64_RAW_SID (the simulator, whose SID runs at the tune clock) they go out
 * as written.
 */
static void sid_write(uint8_t r, uint8_t v)
{
	if (r == 14 || r == 15 || r == 18) {
		osc3_advance(); /* up to now at the old setting */
	}
	sid_regs[r] = v;
	if (r == 18 && (v & 0x08)) {
		osc3_acc = 0;
	}
#ifdef C64_RAW_SID
	emit(r, v);
	return;
#endif
	if (r == 0 || r == 1 || r == 7 || r == 8 || r == 14 || r == 15) {
		uint8_t voice = r / 7, base = voice * 7;
		uint32_t f = sid_regs[base] | (sid_regs[base + 1] << 8);
		uint32_t s = (uint32_t)(((uint64_t)f * clock_hz + C64_OUT_CLOCK_HZ / 2) /
					C64_OUT_CLOCK_HZ);

		if (s > 0xffff) {
			s = 0xffff;
		}
		if ((s & 0xff) != (freq_out[voice] & 0xff)) {
			emit(base, s & 0xff);
		}
		if ((s >> 8) != (freq_out[voice] >> 8)) {
			emit(base + 1, s >> 8);
		}
		freq_out[voice] = s;
	} else {
		emit(r, v);
	}
}

/* -------------------------------------------------- timers and interrupts */

static inline bool due(uint32_t t)
{
	return (int32_t)(CLK - t) >= 0;
}

static inline uint32_t earlier(uint32_t a, uint32_t b)
{
	return (int32_t)(a - b) < 0 ? a : b;
}

static void update_lines(void)
{
	uint8_t nmi = cia2.flags & cia2.mask & 0x1f;

	irq_line = (cia1.flags & cia1.mask & 0x1f) || (vic_flags & vic_mask & 0x0f);
	if (nmi && !nmi_level) {
		nmi_pending = true; /* NMI is edge triggered */
	}
	nmi_level = nmi;
}

static void update_next_event(void)
{
	uint32_t n = raster_next;

#ifdef C64_GAME
	if (game) {
		n = earlier(n, beam_next);
	}
#endif
	for (int i = 0; i < 2; i++) {
		if (cia1.t[i].running && !cia1.t[i].chained) {
			n = earlier(n, cia1.t[i].next);
		}
		if (cia2.t[i].running && !cia2.t[i].chained) {
			n = earlier(n, cia2.t[i].next);
		}
	}
	next_event = n;
}

static uint32_t timer_period(const struct cia_timer *t)
{
	return t->latch < 15 ? 16 : (uint32_t)t->latch + 1; /* no runaway at tiny latches */
}

static uint16_t timer_value(const struct cia_timer *t)
{
	int32_t left;

	if (!t->running || t->chained) {
		return t->value;
	}
	left = (int32_t)(t->next - CLK) - 1;
	if (left < 0) {
		left = 0;
	}
	if (left > t->latch) {
		left = t->latch;
	}
	return left;
}

static void timer_start(struct cia_timer *t)
{
	t->next = CLK + t->value + 1;
	t->running = true;
}

/* Underflow bookkeeping shared by both counting modes */
static void timer_underflow(struct cia *c, int i)
{
	struct cia_timer *t = &c->t[i];

	c->flags |= 1 << i;
	if (t->oneshot) {
		t->running = false;
		t->value = t->latch;
		c->cr[i] &= ~1;
	} else if (t->chained) {
		t->value = t->latch;
	} else {
		t->next += timer_period(t);
	}
}

/* Timer B in "count timer A underflows" mode takes one step */
static void timer_b_count(struct cia *c)
{
	struct cia_timer *b = &c->t[1];

	if (b->running && b->chained) {
		if (b->value == 0) {
			timer_underflow(c, 1);
		} else {
			b->value--;
		}
	}
}

static void timer_stop(struct cia_timer *t)
{
	t->value = timer_value(t);
	t->running = false;
}

static void cia_events(struct cia *c)
{
	for (int i = 0; i < 2; i++) {
		struct cia_timer *t = &c->t[i];

		while (t->running && !t->chained && due(t->next)) {
			timer_underflow(c, i);
			if (i == 0) {
				timer_b_count(c);
			}
		}
	}
}

/* Raster compare: the next CLK at which the beam starts the compare line */
static void raster_schedule(void)
{
	uint32_t line = vic_d012 | ((vic_d011 & 0x80) << 1);
	uint32_t pos, target, delta;

	if (line >= lines) {
		raster_next = CLK + 0x40000000u; /* never matches */
		return;
	}
	pos = CLK % frame_cycles;
	target = line * cycles_per_line;
	delta = target > pos ? target - pos : target + frame_cycles - pos;
	raster_next = CLK + delta;
}

#ifdef C64_GAME
/* A sprite's row as 48 dots, the leftmost in bit 47: 1 where it isn't transparent */
static uint64_t sprite_row(int i, int *width)
{
	uint32_t bank = (uint32_t)(~cia2_pra & 3) << 14;
	uint32_t screen = bank | (uint32_t)(vic_reg[0x18] & 0xf0) << 6;
	uint32_t row = vic_reg[0x17] >> i & 1 ? spr_row[i] / 2 : spr_row[i];
	uint16_t a = (uint16_t)((bank | (uint32_t)ram_rd((uint16_t)(screen + 0x3f8 + i)) << 6) + row * 3);
	uint32_t d = (uint32_t)ram_rd(a) << 16 | (uint32_t)ram_rd(a + 1) << 8 | ram_rd(a + 2);

	if (vic_reg[0x1c] >> i & 1) { /* multicolour: pairs */
		d = (d | d >> 1) & 0x555555;
		d |= d << 1;
	}
	*width = 24;
	if (vic_reg[0x1d] >> i & 1) { /* double width */
		uint64_t w = 0;

		for (int b = 0; b < 24; b++) {
			if (d >> b & 1) {
				w |= (uint64_t)3 << (2 * b);
			}
		}
		*width = 48;
		return w;
	}
	return (uint64_t)d << 24;
}

/* The beam draws a line: which sprites touch */
static void sprites_touch(void)
{
	uint64_t dots[8];
	int x[8], w[8];
	uint8_t have = 0, hit = 0;

	for (int i = 0; i < 8; i++) {
		x[i] = vic_reg[2 * i] | (vic_reg[0x10] >> i & 1) << 8;
	}
	for (int i = 0; i < 7; i++) {
		for (int j = i + 1; j < 8; j++) {
			int d = x[j] - x[i];

			if (!(spr_on >> i & spr_on >> j & 1) || d >= 48 || d <= -48) {
				continue;
			}
			if (!(have >> i & 1)) {
				dots[i] = sprite_row(i, &w[i]);
				have |= (uint8_t)(1 << i);
			}
			if (!(have >> j & 1)) {
				dots[j] = sprite_row(j, &w[j]);
				have |= (uint8_t)(1 << j);
			}
			if (d >= 0 ? dots[i] & dots[j] >> d : dots[j] & dots[i] >> -d) {
				hit |= (uint8_t)(1 << i | 1 << j);
			}
		}
	}
	if (hit && !spr_hit) {
		vic_flags |= 0x04;
	}
	spr_hit |= hit;
}

/* 48 dots of the background from sprite position x on, the first in bit 47: 1 where it is foreground */
static uint64_t ground_row(int x)
{
	const uint8_t d011 = vic_reg[0x11], d016 = vic_reg[0x16], d018 = vic_reg[0x18];
	const int y = beam_line - 0x30 - (d011 & 7);
	const uint32_t bank = (uint32_t)(~cia2_pra & 3) << 14;
	const int first = x - 24 - (d016 & 7), col0 = (first + 64) / 8 - 8, shift = first - 8 * col0;
	uint64_t row = 0;

	if (!(d011 & 0x10) || beam_line < 0x33 || beam_line > 0xfa || y < 0 || y >= 200) {
		return 0;
	}
	for (int i = 0; i < 7; i++) {
		const int col = col0 + i, at = y / 8 * 40 + col;
		uint32_t d = 0;

		if (col >= 0 && col < 40) {
			const uint8_t ch = ram_rd((uint16_t)(bank | (uint32_t)(d018 & 0xf0) << 6 | (uint32_t)at));
			bool pairs = d016 & 0x10;

			if (d011 & 0x20) {
				d = ram_rd((uint16_t)(bank | (uint32_t)(d018 & 0x08) << 10 | (uint32_t)(8 * at + (y & 7))));
			} else {
				d = ram_rd((uint16_t)((bank | (uint32_t)(d018 & 0x0e) << 10) + 8u * (d011 & 0x40 ? ch & 0x3f : ch) + (uint32_t)(y & 7)));
				pairs = pairs && colour_ram[at] & 8;
			}
			if (pairs) { /* of the four colours the upper two */
				d &= 0xaa;
				d |= d >> 1;
			}
		}
		row = row << 8 | d;
	}
	return row >> (8 - shift) & 0xffffffffffff;
}

/* The beam draws a line: which sprites touch the background */
static void sprites_ground(void)
{
	uint8_t hit = 0;

	for (int i = 0; i < 8; i++) {
		int w;

		if ((spr_on & ~spr_ground) >> i & 1) {
			const uint64_t dots = sprite_row(i, &w);

			if (dots && dots & ground_row(vic_reg[2 * i] | (vic_reg[0x10] >> i & 1) << 8)) {
				hit |= (uint8_t)(1 << i);
			}
		}
	}
	if (hit && !spr_ground) {
		vic_flags |= 0x02;
	}
	spr_ground |= hit;
}

static int bits(uint8_t v)
{
	int n = 0;

	for (; v; v &= v - 1) {
		n++;
	}
	return n;
}

/*
 * The beam: at each line's start the picture and the sprites, at its 12th cycle the characters. The VIC-II
 * stops the CPU to read them: 40 cycles in a line where a row of characters begins, 2 per sprite, and 3 to
 * stop it each time. Which instruction that hits isn't exact, but the sum has to be: the game looks at the
 * playfield while its main loop moves it (with 1 to 3 cycles less she fell, or not, where VICE had it otherwise).
 */
static void beam(void)
{
	if (beam_mid) {
		uint8_t d011 = vic_reg[0x11];
		int n = bits(spr_on & 7);

		if (beam_line >= 0x30 && beam_line <= 0xf7 && (d011 & 0x10) && (beam_line & 7) == (d011 & 7)) {
			CLK += 43;
		}
		CLK += n ? 2 * n + 3 : 0;
		beam_next += cycles_per_line - 12;
		beam_line = beam_line + 1 == (int)lines ? 0 : beam_line + 1;
		beam_mid = false;
		return;
	}
	beam_next += 12;
	beam_mid = true;
	if (on_line) {
		on_line(beam_line);
	}
	if (spr_on & (spr_on - 1)) {
		sprites_touch();
	}
	if (ground && spr_on) {
		sprites_ground();
	}
	for (int i = 0; i < 8; i++) {
		uint8_t bit = (uint8_t)(1 << i);

		if (spr_on & bit) {
			if (++spr_row[i] >= (vic_reg[0x17] & bit ? 42 : 21)) {
				spr_on &= (uint8_t)~bit;
			}
		}
		if (!(spr_on & bit) && (vic_reg[0x15] & bit) && vic_reg[2 * i + 1] == (beam_line & 0xff)) {
			spr_on |= bit; /* from the next line on */
			spr_row[i] = 0;
		}
	}
	CLK += spr_on >> 3 ? 2u * (uint32_t)bits(spr_on >> 3) + 3 : 0;
}
#endif

static void process_events(void)
{
#ifdef C64_GAME
	while (game && due(beam_next)) {
		beam();
	}
#endif
	cia_events(&cia1);
	cia_events(&cia2);
	while (due(raster_next)) {
		vic_flags |= 0x01;
		raster_next += frame_cycles;
	}
	update_lines();
	update_next_event();
}

/* Take an interrupt; false if it was dropped (see below) */
static bool interrupt(uint16_t vector)
{
	uint16_t to = c64_read(vector) | (c64_read(vector + 1) << 8);

	if (to == 0x0000) {
		/*
		 * Nothing behind the vector: the tune triggered an interrupt it
		 * never wanted served (an unacknowledged NMI locks out RESTORE).
		 * Drop it rather than run into the idle marker at $0000. The
		 * caller must then run an instruction: an IRQ stays pending.
		 */
		return false;
	}
	cpu_push(&cpu, cpu.pc >> 8);
	cpu_push(&cpu, cpu.pc & 0xff);
	cpu_push(&cpu, (cpu.p & ~FLAG_B) | FLAG_U);
	cpu.p |= FLAG_I;
	cpu.pc = to;
	CLK += 7;
	return true;
}

/* ------------------------------------------------------------- memory */

static uint8_t cia_read(struct cia *c, uint8_t r)
{
	uint8_t v;

#ifdef C64_GAME
	if (game && r == 0x00) {
		return c == &cia1 ? (uint8_t)((cia1_pra | ~cia1_ddra) & ~(joy_1 ? 0 : joy)) : cia2_pra | 0xc0;
	}
	if (game && joy_1 && r == 0x01 && c == &cia1) {
		return (uint8_t)~joy;
	}
	if (game && r == 0x01 && c == &cia1) {
		const uint8_t asked = cia1_ddra & ~cia1_pra;
		uint8_t down = 0;

		for (int i = 0; i < 8; i++) {
			if (asked >> i & 1) {
				down |= keys[i];
			}
		}
		return (uint8_t)~down; /* the rows of the columns that are asked */
	}
#endif
	switch (r) {
	case 0x00: case 0x01: return 0xff; /* no keys, no joystick */
	case 0x04: return timer_value(&c->t[0]) & 0xff;
	case 0x05: return timer_value(&c->t[0]) >> 8;
	case 0x06: return timer_value(&c->t[1]) & 0xff;
	case 0x07: return timer_value(&c->t[1]) >> 8;
	case 0x0d:
		v = c->flags | ((c->flags & c->mask & 0x1f) ? 0x80 : 0);
		c->flags = 0; /* reading acknowledges */
		update_lines();
		return v;
	case 0x0e: return c->cr[0];
	case 0x0f: return c->cr[1];
	default: return 0;
	}
}

/* Hook for a host-side debugging build: log CIA writes */
#ifndef C64_TRACE_CIA
#define C64_TRACE_CIA(c, r, v)
#endif

static void cia_write(struct cia *c, uint8_t r, uint8_t v)
{
	struct cia_timer *t;

	C64_TRACE_CIA(c, r, v);
	switch (r) {
#ifdef C64_GAME
	case 0x00:
		*(c == &cia1 ? &cia1_pra : &cia2_pra) = v;
		return;
	case 0x02:
		if (c == &cia1) {
			cia1_ddra = v;
		}
		return;
#endif
	case 0x04: case 0x06:
		t = &c->t[(r - 4) / 2];
		t->latch = (t->latch & 0xff00) | v;
		break;
	case 0x05: case 0x07:
		t = &c->t[(r - 5) / 2];
		t->latch = (t->latch & 0x00ff) | (v << 8);
		if (!t->running) {
			t->value = t->latch;
		}
		break;
	case 0x0d:
		if (v & 0x80) {
			c->mask |= v & 0x1f;
		} else {
			c->mask &= ~v;
		}
		update_lines();
		break;
	case 0x0e: case 0x0f:
		t = &c->t[r - 0x0e];
		t->oneshot = v & 0x08;
		if (r == 0x0f) {
			/* input modes 2 and 3: timer A underflows (CNT is always high here) */
			bool chained = (v & 0x40) != 0;

			if (chained != t->chained && t->running) {
				timer_stop(t);
			}
			t->chained = chained;
		}
		if (v & 0x10) { /* force load */
			t->value = t->latch;
			if (t->running) {
				t->next = CLK + t->latch + 1;
			}
		}
		if ((v & 1) && !t->running) {
			timer_start(t);
		} else if (!(v & 1) && t->running) {
			timer_stop(t);
		}
		c->cr[r - 0x0e] = v & ~0x10;
		break;
	default:
		return;
	}
	update_next_event();
}

static uint8_t io_read(uint16_t a)
{
	switch (a & 0xff00) {
	case 0xd000: case 0xd100: case 0xd200: case 0xd300: { /* VIC */
		uint32_t line = (CLK / cycles_per_line) % lines;

		switch (a & 0x3f) {
		case 0x11: return (vic_d011 & 0x7f) | ((line & 0x100) ? 0x80 : 0);
		case 0x12: return line & 0xff;
		case 0x19: return vic_flags | 0x70 | ((vic_flags & vic_mask) ? 0x80 : 0);
		case 0x1a: return vic_mask | 0xf0;
#ifdef C64_GAME
		case 0x1e: { /* reading clears it */
			uint8_t v = spr_hit;

			spr_hit = 0;
			return v;
		}
		case 0x1f: {
			uint8_t v = spr_ground;

			spr_ground = 0;
			return v;
		}
		case 0x16: return vic_reg[0x16] | 0xc0;
		case 0x18: return vic_reg[0x18] | 0x01;
		default:
			a &= 0x3f;
			return a < 0x20 ? vic_reg[a] : a < 0x2f ? vic_reg[a] | 0xf0 : 0xff;
#else
		default: return 0;
#endif
		}
	}
	case 0xd400: case 0xd500: case 0xd600: case 0xd700: /* SID */
		if ((a & 0x1f) <= 0x18 || (a & 0x1f) >= 0x1d) {
			return CLK - sid_bus_at < SID_BUS_TTL ? sid_bus : 0;
		}
		if ((a & 0x1f) == 0x1b) {
			return osc3_read();
		}
#ifdef C64_SID_IN
		return sid_in(a & 0x1f, CLK - out_base); /* envelope 3 from the simulator's SID */
#else
		switch (a & 0x1f) {
		case 0x19: case 0x1a: return 0xff; /* paddles */
		default: return 0;
		}
#endif
	case 0xdc00:
		return cia_read(&cia1, a & 0x0f);
	case 0xdd00:
		return cia_read(&cia2, a & 0x0f);
#ifdef C64_GAME
	case 0xd800: case 0xd900: case 0xda00: case 0xdb00:
		return game ? colour_ram[a & 0x3ff] : 0; /* (the upper half isn't connected in a C64) */
#endif
	default:
		return 0;
	}
}

static void io_write(uint16_t a, uint8_t v)
{
	switch (a & 0xff00) {
	case 0xd000: case 0xd100: case 0xd200: case 0xd300:
#ifdef C64_GAME
		if ((a & 0x3f) < 0x2f) {
			vic_reg[a & 0x3f] = v;
		}
#endif
		switch (a & 0x3f) {
		case 0x11: vic_d011 = v; raster_schedule(); update_next_event(); break;
		case 0x12: vic_d012 = v; raster_schedule(); update_next_event(); break;
		case 0x19: vic_flags &= ~(v & 0x0f); update_lines(); break; /* acknowledge */
		case 0x1a: vic_mask = v & 0x0f; update_lines(); break;
		default: break;
		}
		break;
	case 0xd400: case 0xd500: case 0xd600: case 0xd700:
		sid_bus = v;
		sid_bus_at = CLK;
		if ((a & 0x1f) <= 0x18) {
			sid_write(a & 0x1f, v);
		}
		break;
	case 0xdc00:
		cia_write(&cia1, a & 0x0f, v);
		break;
	case 0xdd00:
		cia_write(&cia2, a & 0x0f, v);
		break;
#ifdef C64_GAME
	case 0xd800: case 0xd900: case 0xda00: case 0xdb00:
		colour_ram[a & 0x3ff] = v & 0x0f;
		break;
#endif
	default:
		break; /* colour RAM, expansion: ignored */
	}
}

#ifdef C64_GAME
static const uint8_t *roms; /* the C64's own, c64_game_roms(); NULL: our stubs */
#endif

static uint8_t rom_read(uint16_t a)
{
#ifdef C64_GAME
	if (roms) {
		return roms[a & 0x3fff]; /* the KERNAL's 8 KB behind BASIC's: $E000 is at $2000 */
	}
#endif
	switch (a >> 8) {
	case 0xea: return rom_ea[a & 0xff];
	case 0xfe: return rom_fe[a & 0xff];
	case 0xff: return rom_ff[a & 0xff];
#ifdef C64_GAME
	case 0xe1: /* BASIC's way to GETIN */
		return game && a >= 0xe124 && a <= 0xe126 ? (uint8_t)(0xff004cu >> 8 * (a - 0xe124)) : 0x60;
#endif
	default: return 0x60;
	}
}

/*
 * Set by every write that changes RAM and every I/O access: a loop that does
 * neither can't end by itself (rewriting the same return address on the
 * stack, as JSR/RTS in a polling loop does, is no change).
 */
static bool touched;

static inline uint8_t mem_read(uint16_t a)
{
	if (a >= 0xd000) {
		uint8_t p = ram_rd(1);

		if (a >= 0xe000) {
			return (p & 2) ? rom_read(a) : ram_rd(a);
		}
		if ((p & 3) && (p & 4)) {
			touched = true;
			return io_read(a);
		}
	}
#ifdef C64_GAME
	else if (a >= 0xa000 && a < 0xc000 && roms && (ram_rd(1) & 3) == 3) {
		return roms[a & 0x1fff];
	}
#endif
	return ram_rd(a);
}

static inline void mem_write(uint16_t a, uint8_t v)
{
	if (a >= 0xd000 && a < 0xe000) {
		uint8_t p = ram_rd(1);

		if ((p & 3) && (p & 4)) {
			touched = true;
			io_write(a, v);
			return;
		}
	}
	if (ram_wr(a, v)) {
		touched = true;
	}
}

uint8_t c64_read(uint16_t a)
{
	return mem_read(a);
}

void c64_write(uint16_t a, uint8_t v)
{
	mem_write(a, v);
}

/*
 * The CPU core, compiled here so that its memory accesses inline, and as
 * step(): inlined into the run loops, which saves a call per instruction.
 */
#define CPU_RD mem_read
#define CPU_WR mem_write
#define CPU_STEP_NAME step
#define CPU_STEP_ATTR static inline __attribute__((always_inline))
#include "cpu6502.c"

int cpu_step(struct cpu6502 *c)
{
	return step(c);
}

/* --------------------------------------------------------------- KERNAL */

static void rom_put(uint16_t addr, const uint8_t *code, size_t n)
{
	uint8_t *page = (addr >> 8) == 0xea ? rom_ea : (addr >> 8) == 0xfe ? rom_fe : rom_ff;

	memcpy(&page[addr & 0xff], code, n);
}

static void build_rom(void)
{
	/* IRQ: save registers, JMP ($0314); default handler acks CIA 1 and returns */
	static const uint8_t irq_entry[] = {0x48, 0x8a, 0x48, 0x98, 0x48, 0x6c, 0x14, 0x03};
	static const uint8_t ea31[] = {0x4c, 0x7e, 0xea};      /* JMP $EA7E */
	/* $EA7B: keyboard scan in the real KERNAL, entered by some handlers; skip to the ack */
	static const uint8_t ea7b[] = {0x4c, 0x7e, 0xea};
	static const uint8_t ea7e[] = {0xad, 0x0d, 0xdc};      /* LDA $DC0D, falls into $EA81 */
	static const uint8_t irq_exit[] = {0x68, 0xa8, 0x68, 0xaa, 0x68, 0x40};
	/* NMI: SEI, JMP ($0318); default handler acks CIA 2 and returns */
	static const uint8_t nmi_entry[] = {0x78, 0x6c, 0x18, 0x03};
	static const uint8_t nmi_default[] = {0x48, 0x8a, 0x48, 0x98, 0x48, 0xad, 0x0d, 0xdd,
					      0x4c, 0xbc, 0xfe};
	static const uint8_t rti[] = {0x40};
	static const uint8_t vectors[] = {0x43, 0xfe, 0xe2, 0xfc, 0x48, 0xff};

	/* every other KERNAL call just returns */
	memset(rom_ea, 0x60, sizeof(rom_ea));
	memset(rom_fe, 0x60, sizeof(rom_fe));
	memset(rom_ff, 0x60, sizeof(rom_ff));
	rom_put(0xff48, irq_entry, sizeof(irq_entry));
	rom_put(0xea31, ea31, sizeof(ea31));
	rom_put(0xea7b, ea7b, sizeof(ea7b));
	rom_put(0xea7e, ea7e, sizeof(ea7e));
	rom_put(0xea81, irq_exit, sizeof(irq_exit));
	rom_put(0xfe43, nmi_entry, sizeof(nmi_entry));
	rom_put(0xfe47, nmi_default, sizeof(nmi_default));
	rom_put(0xfebc, irq_exit, sizeof(irq_exit));
	rom_put(0xfe66, rti, 1);
	rom_put(0xfffa, vectors, sizeof(vectors));
}

/* ---------------------------------------------------------- MODE_CALL */

/* PSID rule for $01: bank out only what the routine needs */
static uint8_t bank_for(uint16_t addr)
{
	if (addr < 0xa000) {
		return 0x37;
	}
	if (addr < 0xd000) {
		return 0x36;
	}
	if (addr >= 0xe000) {
		return 0x35;
	}
	return 0x34;
}

/* Call a routine like JSR; true if it returned (to the sentinel at $0000). */
static bool call(uint16_t addr, uint8_t a, uint32_t budget)
{
	uint32_t start = CLK;

	out_base = CLK;
	cpu.sp = 0xff;
	cpu.jammed = 0;
	cpu_push(&cpu, 0xff); /* RTS adds one: $FFFF + 1 = $0000 */
	cpu_push(&cpu, 0xff);
	cpu.a = a;
	cpu.x = 0;
	cpu.y = 0;
	cpu.pc = addr;
	while (cpu.pc != 0x0000) {
		if (cpu.jammed || CLK - start >= budget) {
			return false;
		}
		step(&cpu);
		if (due(next_event)) {
			process_events();
		}
	}
	return true;
}

/* ------------------------------------------------------ MODE_REALTIME */

/* Hook for a host-side debugging build: count skipped cycles */
#ifndef C64_PROFILE_SKIP
#define C64_PROFILE_SKIP(cycles)
#endif

/* Hook for a host-side debugging build: every instruction */
#ifndef C64_TRACE_PC
#define C64_TRACE_PC(pc)
#endif

/* Jump ahead to the next event, but not past end */
static void fast_forward(uint32_t end)
{
	uint32_t t = earlier(next_event, end);

	if ((int32_t)(t - CLK) > 0) {
		C64_PROFILE_SKIP(t - CLK);
		CLK = t;
	}
	if (due(next_event)) {
		process_events();
	}
}

/*
 * A loop that can only end through an interrupt: back at the same address
 * with the same registers, and nothing written or read from I/O on the way
 * (JMP *, or polling a flag that an interrupt sets). Delay loops change a
 * register and raster polling reads I/O, so neither counts.
 */
struct loop_watch {
	uint16_t pc;
	uint8_t a, x, y, p, sp;
};

static struct loop_watch loop;

static bool loop_stuck(uint16_t from)
{
	uint16_t to = cpu.pc;
	bool stuck;

	if (to > from || from - to > 32) {
		return false; /* not a short backward jump */
	}
	stuck = !touched && loop.pc == to && loop.a == cpu.a && loop.x == cpu.x &&
		loop.y == cpu.y && loop.p == cpu.p && loop.sp == cpu.sp;
	loop = (struct loop_watch){to, cpu.a, cpu.x, cpu.y, cpu.p, cpu.sp};
	touched = false;
	return stuck;
}

#ifdef C64_GAME_BOOT
/* RUN: the SYS in the BASIC program's first line; false if there is none */
static bool basic_run(void)
{
	uint16_t a = 0x0805, to = 0;

	while (ram_rd(a) != 0x9e) { /* SYS */
		if (++a == 0x0840) {
			return false;
		}
	}
	for (a++; ram_rd(a) == ' '; a++) {
	}
	for (; ram_rd(a) >= '0' && ram_rd(a) <= '9' && a < 0x0850; a++) {
		to = (uint16_t)(to * 10 + ram_rd(a) - '0');
	}
	cpu.pc = to;
	cpu.sp = 0xf6;
	return to != 0;
}

/*
 * There is no BASIC ROM. An unpacker ends with one of BASIC's ways to start the program it has unpacked
 * (CLR, RUN, the next statement): do that. Anything else there (printing a line) returns at once.
 */
static bool basic_rom(void)
{
	uint16_t pc = cpu.pc;

	if (roms || pc < 0xa000 || pc >= 0xc000 || (ram_rd(1) & 3) != 3) {
		return false;
	}
	if ((pc == 0xa660 || pc == 0xa871 || pc == 0xa7ae) && basic_run()) {
		return true;
	}
	cpu.pc = (uint16_t)((ram_rd(0x100 + (uint8_t)(cpu.sp + 1)) | ram_rd(0x100 + (uint8_t)(cpu.sp + 2)) << 8) + 1);
	cpu.sp += 2;
	CLK += 6;
	return true;
}
#endif

static void run_realtime(uint32_t len)
{
	uint32_t end = out_base + len;

	while (!due(end)) {
		if (nmi_pending) {
			nmi_pending = false;
			if (interrupt(0xfffa)) {
				continue;
			}
		}
		if (irq_line && !(cpu.p & FLAG_I) && interrupt(0xfffe)) {
			loop.pc = 0;
			continue;
		}
		if (cpu.pc == 0x0000) {
			/* init returned: idle like BASIC, interrupts on */
			cpu.p &= ~FLAG_I;
			fast_forward(end);
			continue;
		}
		if (cpu.jammed) {
			fast_forward(end);
			continue;
		}

#ifdef C64_GAME_BOOT
		if (basic_rom()) {
			if (due(next_event)) {
				process_events();
			}
			continue;
		}
#endif

		uint16_t pc = cpu.pc;

		C64_TRACE_PC(pc);
		step(&cpu);
		if (due(next_event)) {
			process_events();
		}
		if (cpu.pc <= pc && loop_stuck(pc)) {
			fast_forward(end);
		}
	}
}

/* ---------------------------------------------------------------- API */

uint8_t *c64_reset(void)
{
	static const uint8_t vectors[] = {0x31, 0xea, 0x66, 0xfe, 0x47, 0xfe};

	ram_clear();
#ifdef C64_GAME
	game = false;
	roms = NULL;
	joy_1 = false;
	ground = false;
#endif
	/* Memory as the KERNAL leaves it after boot; the tune may load over it */
	ram_wr(0, 0x2f);
	ram_wr(1, 0x37);
	c64_load(0x0314, vectors, sizeof(vectors));
#ifdef C64_PAGED
	return NULL;
#else
	return ram;
#endif
}

void c64_load(uint16_t addr, const uint8_t *data, uint32_t len)
{
	for (uint32_t i = 0; i < len && addr + i <= 0xffff; i++) {
		ram_wr((uint16_t)(addr + i), data[i]);
	}
}

int c64_start(const struct sid_tune *t, int song)
{
	bool ntsc = ((t->flags >> 2) & 3) == 2;
	uint32_t speed_bit;

	build_rom();
	memset(&cpu, 0, sizeof(cpu));
	cpu.p = FLAG_U | FLAG_I;

	clock_hz = ntsc ? NTSC_HZ : PAL_HZ;
	cycles_per_line = ntsc ? 65 : 63;
	lines = ntsc ? 263 : 312;
	frame_cycles = cycles_per_line * lines;
	ram_wr(0x02a6, ntsc ? 0 : 1);

	/* VIC and CIAs as the KERNAL leaves them: CIA 1 timer A IRQ at about 60 Hz */
	vic_d011 = 0x1b;
	vic_d012 = 0;
	vic_flags = 0;
	vic_mask = 0;
	memset(&cia1, 0, sizeof(cia1));
	memset(&cia2, 0, sizeof(cia2));
	for (int i = 0; i < 2; i++) {
		cia1.t[i].latch = cia1.t[i].value = 0xffff;
		cia2.t[i].latch = cia2.t[i].value = 0xffff;
	}
	cia1.t[0].latch = cia1.t[0].value = ntsc ? 0x4295 : 0x4025;
	timer_start(&cia1.t[0]);
	cia1.cr[0] = 0x01;
	cia1.mask = 0x01;
	nmi_pending = false;
	nmi_level = 0;
	raster_schedule();
	update_lines();
	update_next_event();

	memset(sid_regs, 0, sizeof(sid_regs));
	sid_bus = 0;
	sid_bus_at = CLK - SID_BUS_TTL;
	memset(freq_out, 0, sizeof(freq_out));
	osc3_acc = 0;
	osc3_lfsr = 0x7ffff8;
	osc3_clk = CLK;

	if (song < 1 || song > t->songs) {
		song = t->start_song;
	}
	speed_bit = (t->speed >> (song - 1 > 31 ? 31 : song - 1)) & 1;

	if (!t->rsid && t->play != 0) {
		bool returned;

		mode = MODE_CALL;
		play_addr = t->play;
		ram_wr(1, bank_for(t->init));
		returned = call(t->init, song - 1, INIT_BUDGET);
		period = speed_bit ? timer_period(&cia1.t[0]) : frame_cycles;
		if (period < 1000) {
			period = frame_cycles; /* nonsense timer value */
		}
		out_base = CLK;
		return returned ? 0 : -1;
	}

	/* Real time: init becomes the main program, returning to the idle sentinel */
	mode = MODE_REALTIME;
	ram_wr(1, t->rsid ? 0x37 : bank_for(t->init));
	cpu.sp = 0xff;
	cpu_push(&cpu, 0xff);
	cpu_push(&cpu, 0xff);
	cpu.a = song - 1;
	cpu.pc = t->init;
	if (t->rsid) {
		cpu.p &= ~FLAG_I; /* like SYS from BASIC */
	}
	period = frame_cycles;
	out_base = CLK;
	return 0;
}

int c64_play(void)
{
	if (mode == MODE_REALTIME) {
		run_realtime(period);
		out_base += period;
		return cpu.jammed ? -1 : 0;
	}

	uint32_t start = CLK;
	bool ok;

	ram_wr(1, bank_for(play_addr));
	ok = call(play_addr, 0, PLAY_BUDGET);
	if ((int32_t)(start + period - CLK) > 0) {
		CLK = start + period; /* time passes until the next call */
		if (due(next_event)) {
			process_events();
		}
	}
	return ok ? 0 : -1;
}

#ifdef C64_GAME
static void cia_state(struct cia *c, const struct c64_cia_state *st)
{
	memset(c, 0, sizeof(*c));
	c->mask = st->mask & 0x1f;
	for (int i = 0; i < 2; i++) {
		struct cia_timer *t = &c->t[i];

		t->latch = st->latch[i];
		t->value = st->timer[i];
		t->oneshot = st->cr[i] & 0x08;
		t->chained = i == 1 && (st->cr[i] & 0x40);
		c->cr[i] = st->cr[i] & ~0x10;
		if (st->cr[i] & 1) {
			timer_start(t);
		}
	}
}

void c64_game_port_1(void)
{
	joy_1 = true;
}

void c64_game_ground(void)
{
	ground = true;
}

void c64_game_roms(const uint8_t *basic_kernal)
{
	roms = basic_kernal;
}

bool c64_game_start(const struct c64_state *st)
{
	static const struct sid_tune pal = {.rsid = true, .songs = 1};

	if (memcmp(st->magic, "C64GAME2", 8) != 0) {
		return false;
	}
	/* GETIN, of one key: LDX $C6, BEQ, LDX #0, STX $C6, LDA $0277, RTS; TXA, RTS */
	static const uint8_t getin[] = {0xa6, 0xc6, 0xf0, 0x08, 0xa2, 0x00, 0x86, 0xc6, 0xad, 0x77, 0x02, 0x60, 0x8a, 0x60};
	static const uint8_t jmp_getin[] = {0x4c, 0x00, 0xff};
	static const uint16_t kept[] = {0x0001, 0x01fe, 0x01ff, 0x02a6}; /* c64_start() writes there */
	uint8_t was[4];

	for (int i = 0; i < 4; i++) {
		was[i] = ram_rd(kept[i]);
	}
	c64_start(&pal, 1); /* the ROM, PAL, the SID; real time */
	for (int i = 0; i < 4; i++) {
		ram_wr(kept[i], was[i]);
	}
	rom_put(0xff00, getin, sizeof(getin));
	rom_put(0xffe4, jmp_getin, sizeof(jmp_getin));
	cpu.pc = st->pc;
	cpu.a = st->a;
	cpu.x = st->x;
	cpu.y = st->y;
	cpu.sp = st->sp;
	cpu.p = st->p | FLAG_U;
	CLK = st->line * cycles_per_line + st->cycle;
	out_base = osc3_clk = CLK;
	sid_bus_at = CLK - SID_BUS_TTL;

	memcpy(vic_reg, st->vic, sizeof(vic_reg));
	for (int i = 0; i < 0x400; i++) {
		colour_ram[i] = st->colour[i] & 0x0f;
	}
	vic_d011 = vic_reg[0x11];
	vic_d012 = vic_reg[0x12];
	vic_mask = vic_reg[0x1a] & 0x0f;
	vic_flags = st->vic_flags & 0x0f;
	cia_state(&cia1, &st->cia[0]);
	cia_state(&cia2, &st->cia[1]);
	cia1_pra = st->cia[0].pra;
	cia1_ddra = st->cia[0].ddra;
	cia2_pra = st->cia[1].pra;

	for (int i = 0; i <= 0x18; i++) {
		sid_write((uint8_t)i, st->sid[i]);
	}

	joy = 0;
	spr_on = spr_hit = spr_ground = 0;
	beam_line = st->line + 1; /* (what is being drawn just now is missed) */
	beam_mid = false;
	beam_next = (uint32_t)beam_line * cycles_per_line;
	game = true;
	raster_schedule();
	update_lines();
	update_next_event();
	return true;
}

bool c64_game_frame(uint8_t joystick)
{
	joy = joystick & 0x1f;
	run_realtime(period);
	out_base += period;
	if (CLK >= 0x40000000u) { /* after 18 minutes: the beam's place is CLK's remainder, so it must not wrap */
		uint32_t back = CLK / frame_cycles * frame_cycles;

		CLK -= back;
		out_base -= back;
		raster_next -= back;
		beam_next -= back;
		osc3_clk -= back;
		sid_bus_at -= back;
		for (int i = 0; i < 2; i++) {
			cia1.t[i].next -= back;
			cia2.t[i].next -= back;
		}
		update_next_event();
	}
	return !cpu.jammed;
}

void c64_keys(uint8_t down)
{
	keys[7] = down;
}

void c64_key_down(int key, bool down)
{
	const uint8_t bit = (uint8_t)(1 << (key & 7));

	if (down) {
		keys[key >> 3 & 7] |= bit;
	} else {
		keys[key >> 3 & 7] &= (uint8_t)~bit;
	}
}

void c64_key(uint8_t petscii)
{
	ram_wr(0x0277, petscii);
	ram_wr(0x00c6, 1);
}

void c64_on_line(void (*fn)(int line))
{
	on_line = fn;
}

uint8_t c64_vic(int reg)
{
	return vic_reg[reg & 0x3f];
}

uint8_t c64_vic_bank(void)
{
	return cia2_pra & 3;
}

const uint8_t *c64_colours(void)
{
	return colour_ram;
}

int c64_sprite(int i)
{
	return spr_on >> i & 1 ? (vic_reg[0x17] >> i & 1 ? spr_row[i] / 2 : spr_row[i]) : -1;
}

#ifdef C64_GAME_BOOT
bool c64_game_boot(const uint8_t *prg, uint32_t len)
{
	static const struct { uint16_t at; uint16_t to; } words[] = {
		{0x002b, 0x0801}, {0x0037, 0xa000}, {0x0314, 0xea31}, {0x0316, 0xfe66}, {0x0318, 0xfe47},
	};
	struct c64_state st;
	uint32_t load = len < 2 ? 0 : prg[0] | (uint32_t)prg[1] << 8;

	if (load != 0x0801 || load + len - 2 > 0xd000) {
		return false;
	}
	c64_reset();
	for (int i = 0; i < 1000; i++) {
		ram_wr((uint16_t)(0x0400 + i), ' ');
	}
	ram_wr(0x0000, 0x2f);
	ram_wr(0x0001, 0x37);
	ram_wr(0x0288, 0x04);
	for (unsigned i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
		ram_wr(words[i].at, words[i].to & 0xff);
		ram_wr(words[i].at + 1, words[i].to >> 8);
	}
	c64_load((uint16_t)load, prg + 2, len - 2);
	ram_wr(0x002d, (uint8_t)(load + len - 2));
	ram_wr(0x002e, (uint8_t)((load + len - 2) >> 8));

	memset(&st, 0, sizeof(st));
	memcpy(st.magic, "C64GAME2", 8);
	st.p = FLAG_Z;
	st.vic[0x11] = 0x1b;
	st.vic[0x16] = 0xc8;
	st.vic[0x18] = 0x15;
	st.vic[0x20] = 14;
	st.vic[0x21] = 6;
	memset(st.colour, 14, sizeof(st.colour));
	st.cia[0] = (struct c64_cia_state){.timer = {0x4025}, .latch = {0x4025}, .pra = 0x7f, .ddra = 0xff, .mask = 1, .cr = {1}};
	st.cia[1] = (struct c64_cia_state){.pra = 0x97, .ddra = 0x3f};
	memset(keys, 0, sizeof(keys));
	return c64_game_start(&st) && basic_run();
}

void c64_space(bool down)
{
	keys[7] = down ? C64_KEY_SPACE : 0;
}

static void cia_save(const struct cia *c, struct c64_cia_state *st)
{
	st->mask = c->mask;
	for (int i = 0; i < 2; i++) {
		st->timer[i] = timer_value(&c->t[i]);
		st->latch[i] = c->t[i].latch;
		st->cr[i] = (uint8_t)((c->cr[i] & ~1) | (c->t[i].running ? 1 : 0));
	}
}

void c64_game_save(struct c64_state *st)
{
	uint32_t at = CLK % frame_cycles;

	memset(st, 0, sizeof(*st));
	memcpy(st->magic, "C64GAME2", 8);
	st->pc = cpu.pc;
	st->a = cpu.a;
	st->x = cpu.x;
	st->y = cpu.y;
	st->sp = cpu.sp;
	st->p = cpu.p;
	st->line = (uint16_t)(at / cycles_per_line);
	st->cycle = (uint8_t)(at % cycles_per_line);
	st->vic_flags = vic_flags;
	memcpy(st->vic, vic_reg, sizeof(st->vic));
	cia_save(&cia1, &st->cia[0]);
	cia_save(&cia2, &st->cia[1]);
	st->cia[0].pra = cia1_pra;
	st->cia[0].ddra = cia1_ddra;
	st->cia[1].pra = cia2_pra;
	memcpy(st->sid, sid_regs, sizeof(st->sid));
	memcpy(st->colour, colour_ram, sizeof(st->colour));
}
#endif
#endif

uint16_t c64_pc(void)
{
	return cpu.pc;
}

uint32_t c64_period_cycles(void)
{
	return period;
}

uint32_t c64_clock_hz(void)
{
	return clock_hz;
}

const uint8_t *c64_sid_regs(void)
{
	return sid_regs;
}

const char *c64_mode_name(void)
{
	return mode == MODE_CALL ? "play call" : "real time";
}
