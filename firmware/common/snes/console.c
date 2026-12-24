/* console.h: the SNES around its two processors */
#include <stddef.h>
#include <string.h>

#include "console.h"
#ifndef CON_LOROM
#include "smk.h"
#endif

#ifdef PICO_BUILD
#include "pico.h"
#define FAST __not_in_flash("console")
#else
#define FAST
#endif

#define LINE 1364
#define LINES 262
#define VBLANK 225
#define FRAME (LINE * LINES)
#define CPU_LINE 1324         /* the memory's refresh takes 40 */
/* sound cycles in a master cycle, times 2^32: 32040 * 32 in 60 frames */
#define SPC_RATE 205371735ull

uint32_t (*con_clock)(void);
uint32_t con_spc_time;
void (*con_dsp)(struct console *c, uint32_t t, uint8_t adr, uint8_t val);

#define CON(s) ((struct console *)(s))   /* the processor is its first part */

/* Time */
static void sync(struct console *c)
{
	const int32_t used = c->given - c->cpu.cyc;
	c->now += c->rate == LINE ? used : (int32_t)((int64_t)used * LINE / c->rate);
	c->given = c->cpu.cyc;
}
static int32_t irq_at(const struct console *c)
{
	if (!(c->mode & 0x20) || c->vtime >= LINES) return FRAME * 2;
	return c->vtime * LINE + (c->mode & 0x10 ? c->htime * 4 : 0);
}
static const uint8_t bytes[8] = { 1, 2, 2, 4, 4, 4, 2, 4 };
#ifdef CON_LOROM
/* What the HDMA takes of a line, on average over the picture: its tables say on which lines it writes. (F-Zero leaves
 * little of a frame unused: as below, each channel writing on each line, it would run at half its speed) */
static void hdma_cost(struct console *c)
{
	int sum = 0;
	for (int i = 0; i < 8; i++) if (c->hdma >> i & 1) {
		const struct con_dma *d = &c->dma[i];
		const uint32_t each = 8u * bytes[d->mode & 7];
		uint32_t at = (uint32_t)d->bank << 16 | d->adr;
		for (int line = 0; line < VBLANK - 1; ) {
			const uintptr_t p = c->cpu.rd[at >> 13];
			const uint32_t n = p ? *(const uint8_t *)(p + at) : 0;
			if (!n) break;
			uint32_t lines = n & 0x7F ? n & 0x7F : 128;
			if (lines > (uint32_t)(VBLANK - 1 - line)) lines = (uint32_t)(VBLANK - 1 - line);
			const uint32_t writes = n & 0x80 ? lines : 1;
			sum += (int)(writes * each + lines * 8) + (d->mode & 0x40 ? 16 : 0);
			at += 1 + (d->mode & 0x40 ? 2 : writes * bytes[d->mode & 7]);
			line += (int)lines;
		}
	}
	c->hline = c->hdma ? 8 + sum / (VBLANK - 1) : 0;
}
#endif
static void plan(struct console *c)
{
	const int32_t t = c->now;
	int32_t next = c->vblank ? FRAME : VBLANK * LINE;
	const int32_t q = irq_at(c);
	if (q > t && q < next) next = q;
	c->rate = CPU_LINE;
#ifdef CON_LOROM
	if (!c->vblank) c->rate -= c->hline;
#else
	if (!c->vblank && c->hdma) {
		int cost = 8;
		for (int i = 0; i < 8; i++) if (c->hdma >> i & 1) cost += 8 + 8 * bytes[c->dma[i].mode & 7];
		c->rate -= cost;
	}
#endif
	c->next = next;
	const int32_t left = next - t;
	c->cpu.cyc = c->given = left > 0 ? (int32_t)((int64_t)left * c->rate / LINE) + 1 : 0;
}

/* The sound's side */
static uint32_t spc_time(const struct console *c) { return c->ticks0 + (uint32_t)(c->heard + c->budget - c->spc.cyc); }
uint32_t con_dsp_time(const struct console *c) { return spc_time(c) >> 5; }
static void listen(struct console *c)
{
	const int32_t to = (int32_t)((uint64_t)(uint32_t)c->now * SPC_RATE >> 32);
	if (to <= c->heard) return;
	const uint32_t t0 = con_clock ? con_clock() : 0;
	c->budget = c->spc.cyc = to - c->heard;
	spc_run(&c->spc);
	c->heard += c->budget - c->spc.cyc;
	c->budget = c->spc.cyc = 0;
	if (con_clock) con_spc_time += con_clock() - t0;
}
static void timer(struct console *c, int i)
{
	const uint32_t t = spc_time(c) >> (i == 2 ? 4 : 7);
	uint32_t n = t - c->timer[i].last;
	c->timer[i].last = t;
	if (!c->timer[i].on || !n) return;
	const uint32_t period = c->timer[i].target ? c->timer[i].target : 256;
	uint32_t first = (c->timer[i].target - c->timer[i].divider) & 0xFF;
	if (!first) first = 256;
	if (n < first) { c->timer[i].divider = (uint8_t)(c->timer[i].divider + n); return; }
	n -= first;
	c->timer[i].count = (c->timer[i].count + 1 + n / period) & 15;
	c->timer[i].divider = (uint8_t)(n % period);
}
#define OF_SPC(s) ((struct console *)((char *)(s) - offsetof(struct console, spc)))
uint32_t FAST spc_in(struct spc *s, uint32_t a)
{
	struct console *c = OF_SPC(s);
	switch (a) {
	case 0xF2: return c->dspadr;
	case 0xF3: return c->dsp[c->dspadr & 0x7F];
	case 0xF4: case 0xF5: case 0xF6: case 0xF7: return c->in[a - 0xF4];
	case 0xF8: case 0xF9: return s->ram[a];
	case 0xFD: case 0xFE: case 0xFF: {
		timer(c, (int)(a - 0xFD));
		const uint32_t n = c->timer[a - 0xFD].count;
		c->timer[a - 0xFD].count = 0;
		return n;
	}
	default: return 0;
	}
}
static void boot_rom(struct spc *s, bool on)
{
	if (on == !!s->rom) return;
	uint8_t t[64];
	memcpy(t, s->ram + 0xFFC0, 64);
	memcpy(s->ram + 0xFFC0, s->under, 64);
	memcpy(s->under, t, 64);
	s->rom = on;
}
void FAST spc_out(struct spc *s, uint32_t a, uint32_t v)
{
	struct console *c = OF_SPC(s);
	switch (a) {
	case 0xF1:
		for (int i = 0; i < 3; i++) {
			timer(c, i);
			if (!c->timer[i].on && v >> i & 1) c->timer[i].divider = c->timer[i].count = 0;
			c->timer[i].on = v >> i & 1;
		}
		if (v & 0x10) c->in[0] = c->in[1] = 0;
		if (v & 0x20) c->in[2] = c->in[3] = 0;
		boot_rom(s, v & 0x80);
		break;
	case 0xF2: c->dspadr = (uint8_t)v; break;
	case 0xF3: if (c->dspadr < 0x80) { if (con_dsp) con_dsp(c, spc_time(c) >> 5, c->dspadr, (uint8_t)v); c->dsp[c->dspadr] = (uint8_t)v; c->dspwrites++; } break;
	case 0xF4: case 0xF5: case 0xF6: case 0xF7: c->out[a - 0xF4] = (uint8_t)v; break;
	case 0xFA: case 0xFB: case 0xFC: timer(c, (int)(a - 0xFA)); c->timer[a - 0xFA].target = (uint8_t)v; break;
	}
	s->ram[a] = (uint8_t)v;
}

/* The picture's memories */
static uint32_t vram_at(const struct console *c)
{
	const uint32_t a = c->vadr;
	switch (c->vmode >> 2 & 3) {
	case 1: return (a & 0xFF00) | (a & 0xE0) >> 5 | (a & 0x1F) << 3;
	case 2: return (a & 0xFE00) | (a & 0x1C0) >> 6 | (a & 0x3F) << 3;
	case 3: return (a & 0xFC00) | (a & 0x380) >> 7 | (a & 0x7F) << 3;
	}
	return a;
}
static void vram_on(struct console *c) { static const uint8_t by[4] = { 1, 32, 128, 128 }; c->vadr += by[c->vmode & 3]; }
static void vram_fetch(struct console *c) { const uint32_t a = vram_at(c) & 0x7FFF; c->vread = (uint16_t)(c->vram[2 * a] | c->vram[2 * a + 1] << 8); }

static uint32_t b_in(struct console *c, uint32_t a)
{
	if (a >= 0x40 && a < 0x80) { sync(c); listen(c); return c->out[a & 3]; }
	switch (a) {
	case 0x34: case 0x35: case 0x36: return (uint32_t)((int16_t)c->ppu[0x1B] * (int8_t)(c->ppu[0x1C] >> 8)) >> 8 * (a - 0x34) & 0xFF;
	case 0x38: { const uint32_t o = c->oadr++; c->oadr &= 0x3FF; return c->oam[o & 0x200 ? 0x200 | (o & 0x1F) : o]; }
	case 0x39: { const uint32_t v = c->vread & 0xFF; if (!(c->vmode & 0x80)) { vram_fetch(c); vram_on(c); } return v; }
	case 0x3A: { const uint32_t v = c->vread >> 8; if (c->vmode & 0x80) { vram_fetch(c); vram_on(c); } return v; }
	case 0x3B: { const uint32_t v = c->cg[c->cadr++ & 0x1FF]; return v; }
	case 0x3E: return 1;
	case 0x3F: return 3 | (c->frames & 1) << 7;
	case 0x80: { const uint32_t v = c->ram[c->port]; c->port = (c->port + 1) & 0x1FFFF; return v; }
	}
	return 0;
}
static void b_out(struct console *c, uint32_t a, uint32_t v)
{
	if (a >= 0x40) {
		if (a < 0x80) { sync(c); listen(c); c->in[a & 3] = (uint8_t)v; return; }
		switch (a) {
		case 0x80: c->ram[c->port] = (uint8_t)v; c->port = (c->port + 1) & 0x1FFFF; break;
		case 0x81: c->port = (c->port & 0x1FF00) | v; break;
		case 0x82: c->port = (c->port & 0x100FF) | v << 8; break;
		case 0x83: c->port = (c->port & 0xFFFF) | (v & 1) << 16; break;
		}
		return;
	}
	switch (a) {
	case 0x02: c->oset = (uint16_t)((c->oset & 0x200) | v << 1); c->oadr = c->oset; break;
	case 0x03: c->oset = (uint16_t)((c->oset & 0x1FE) | (v & 1) << 9); c->oadr = c->oset; break;
	case 0x04: {
		const uint32_t o = c->oadr;
		c->oadr = (o + 1) & 0x3FF;
		if (o & 0x200) c->oam[0x200 | (o & 0x1F)] = (uint8_t)v;
		else if (o & 1) { c->oam[o - 1] = c->olow; c->oam[o] = (uint8_t)v; }
		else c->olow = (uint8_t)v;
		return;
	}
	case 0x0D: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14:
	case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20:
		c->ppu[a] = (uint16_t)(v << 8 | c->twice);
		c->twice = (uint8_t)v;
		return;
	case 0x15: c->vmode = (uint8_t)v; break;
	case 0x16: c->vadr = (uint16_t)((c->vadr & 0xFF00) | v); vram_fetch(c); break;
	case 0x17: c->vadr = (uint16_t)((c->vadr & 0xFF) | v << 8); vram_fetch(c); break;
	case 0x18: c->vram[2 * (vram_at(c) & 0x7FFF)] = (uint8_t)v; if (!(c->vmode & 0x80)) vram_on(c); return;
	case 0x19: c->vram[2 * (vram_at(c) & 0x7FFF) + 1] = (uint8_t)v; if (c->vmode & 0x80) vram_on(c); return;
	case 0x21: c->cadr = (uint16_t)(v << 1); break;
	case 0x22:
		if (c->cadr & 1) { c->cg[(c->cadr & 0x1FF) - 1] = c->clow; c->cg[c->cadr & 0x1FF] = (uint8_t)v; } else c->clow = (uint8_t)v;
		c->cadr++;
		return;
	}
	c->ppu[a] = (uint16_t)v;
}

static void FAST dma(struct console *c, uint32_t which)
{
	static const uint8_t by[8][4] = { { 0, 0, 0, 0 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 }, { 0, 1, 2, 3 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 } };
	sync(c);
	int32_t took = 24;
	for (int i = 0; i < 8; i++) if (which >> i & 1) {
		struct con_dma *d = &c->dma[i];
		const uint32_t n = d->size ? d->size : 0x10000, bank = (uint32_t)d->bank << 16;
		const int step = d->mode & 8 ? 0 : d->mode & 0x10 ? -1 : 1;
		uint16_t a = d->adr;
		took += 8 + 8 * (int32_t)n;
		for (uint32_t k = 0; k < n; k++, a = (uint16_t)(a + step)) {
			const uint32_t e = bank | a, b = (d->port + by[d->mode & 7][k & 3]) & 0xFF;
			if (d->mode & 0x80) { const uint32_t v = b_in(c, b); const uintptr_t p = c->cpu.wr[e >> 13]; if (p) *(uint8_t *)(p + e) = (uint8_t)v; }
			else { const uintptr_t p = c->cpu.rd[e >> 13]; b_out(c, b, p ? *(const uint8_t *)(p + e) : 0); }
		}
		d->adr = a;
		d->size = 0;
	}
	c->given = c->cpu.cyc;
	c->now += took;
	plan(c);
}

uint32_t w65_in(struct w65 *s, uint32_t adr)
{
	struct console *c = CON(s);
	const uint32_t bank = adr >> 16 & 0x7F, a = adr & 0xFFFF;
#ifdef CON_LOROM
	if (bank >= 0x70 && a < 0x8000) return c->sram[a & 0x7FF];
	if (bank >= 0x40) return 0;
#else
	if (bank >= 0x40) return 0;
	if (a >= 0x6000) {
		if (bank < 0x20) return a < 0x7000 ? smk_dsp_read() : smk_dsp_status();
		return c->sram[a & 0x7FF];
	}
#endif
	if (a >= 0x2100 && a < 0x2200) return b_in(c, a & 0xFF);
	switch (a) {
	case 0x4016: { const uint32_t v = c->latch >> 15; if (!c->strobe) c->latch = (uint16_t)(c->latch << 1 | 1); return v; }
	case 0x4017: return 0x1C;
	case 0x4210: { const uint32_t v = 2 | c->nmi << 7; c->nmi = 0; return v | 0x40; }
	case 0x4211: { const uint32_t v = (uint32_t)c->irq << 7; c->irq = 0; s->irq = 0; return v | 0x42; }
	case 0x4212: {
		sync(c);
		const int32_t h = c->now % LINE, since = c->now - VBLANK * LINE;
		return (h < 4 || h >= 1096 ? 0x40 : 0) | (c->vblank ? 0x80 : 0) | ((c->mode & 1) && since >= 0 && since < 4224);
	}
	case 0x4214: return c->quot & 0xFF;
	case 0x4215: return c->quot >> 8;
	case 0x4216: return c->prod & 0xFF;
	case 0x4217: return c->prod >> 8;
	case 0x4218: return c->pad & 0xFF;
	case 0x4219: return c->pad >> 8;
	case 0x421A: case 0x421B: case 0x421C: case 0x421D: case 0x421E: case 0x421F: return 0;
	}
	if (a >= 0x4300 && a < 0x4380) {
		const struct con_dma *d = &c->dma[a >> 4 & 7];
		switch (a & 15) {
		case 0: return d->mode;
		case 1: return d->port;
		case 2: return d->adr & 0xFF;
		case 3: return d->adr >> 8;
		case 4: return d->bank;
		case 5: return d->size & 0xFF;
		case 6: return d->size >> 8;
		case 7: return d->ibank;
		}
	}
	return 0x42;
}
void w65_out(struct w65 *s, uint32_t adr, uint32_t v)
{
	struct console *c = CON(s);
	const uint32_t bank = adr >> 16 & 0x7F, a = adr & 0xFFFF;
#ifdef CON_LOROM
	if (bank >= 0x70 && a < 0x8000) { c->sram[a & 0x7FF] = (uint8_t)v; return; }
	if (bank >= 0x40) return;
#else
	if (bank >= 0x40) return;
	if (a >= 0x6000) {
		if (a >= 0x8000) return;
		if (bank >= 0x20) c->sram[a & 0x7FF] = (uint8_t)v;
		else if (a < 0x7000) smk_dsp_write((uint8_t)v);
		return;
	}
#endif
	if (a >= 0x2100 && a < 0x2200) { b_out(c, a & 0xFF, v); return; }
	if (a >= 0x4300 && a < 0x4380) {
		struct con_dma *d = &c->dma[a >> 4 & 7];
		switch (a & 15) {
		case 0: d->mode = (uint8_t)v; break;
		case 1: d->port = (uint8_t)v; break;
		case 2: d->adr = (uint16_t)((d->adr & 0xFF00) | v); break;
		case 3: d->adr = (uint16_t)((d->adr & 0xFF) | v << 8); break;
		case 4: d->bank = (uint8_t)v; break;
		case 5: d->size = (uint16_t)((d->size & 0xFF00) | v); break;
		case 6: d->size = (uint16_t)((d->size & 0xFF) | v << 8); break;
		case 7: d->ibank = (uint8_t)v; break;
		}
		return;
	}
	switch (a) {
	case 0x4016: c->strobe = v & 1; if (v & 1) c->latch = c->pad; break;
	case 0x4200:
		sync(c);
		if (!(v & 0x30)) { c->irq = 0; s->irq = 0; }
		if (!(c->mode & 0x80) && (v & 0x80) && c->nmi) s->nmi = 1;
		c->mode = (uint8_t)v;
		plan(c);
		if (s->nmi) { c->now += 1; s->cyc = c->given = 0; }   /* at once */
		break;
	case 0x4202: c->mul = (uint8_t)v; break;
	case 0x4203: c->prod = (uint16_t)(c->mul * v); break;
	case 0x4204: c->div = (uint16_t)((c->div & 0xFF00) | v); break;
	case 0x4205: c->div = (uint16_t)((c->div & 0xFF) | v << 8); break;
	case 0x4206:
		c->quot = v ? (uint16_t)(c->div / v) : 0xFFFF;
		c->prod = v ? (uint16_t)(c->div % v) : c->div;
		break;
	case 0x4207: c->htime = (uint16_t)((c->htime & 0x100) | v); goto when;
	case 0x4208: c->htime = (uint16_t)((c->htime & 0xFF) | (v & 1) << 8); goto when;
	case 0x4209: c->vtime = (uint16_t)((c->vtime & 0x100) | v); goto when;
	case 0x420A: c->vtime = (uint16_t)((c->vtime & 0xFF) | (v & 1) << 8);
	when: sync(c); plan(c); break;
	case 0x420B: if (v) dma(c, v); break;
	case 0x420C: sync(c); c->hdma = (uint8_t)v;
#ifdef CON_LOROM
		if (!c->vblank) hdma_cost(c);
#endif
		plan(c);
		break;
	}
}

static void event(struct console *c)
{
	sync(c);
	if (c->now < c->next) { plan(c); return; }
	if (irq_at(c) == c->next) { c->irq = 1; c->cpu.irq = 1; }
	if (!c->vblank && c->now >= VBLANK * LINE) {
		listen(c);
		c->vblank = c->done = true;
		c->nmi = 1;
		if (c->mode & 0x80) c->cpu.nmi = 1;
	} else if (c->now >= FRAME) {
		listen(c);
		c->now -= FRAME;
		c->heard -= (int32_t)((uint64_t)FRAME * SPC_RATE >> 32);
		c->ticks0 += (uint32_t)((uint64_t)FRAME * SPC_RATE >> 32);
		c->vblank = false;
#ifdef CON_LOROM
		hdma_cost(c);
#endif
		c->nmi = 0;
		c->frames++;
		if (irq_at(c) == 0) { c->irq = 1; c->cpu.irq = 1; }
	}
	plan(c);
}
void con_frame(struct console *c, uint16_t pad)
{
	c->pad = pad;
	for (c->done = false; !c->done; ) {
		w65_run(&c->cpu);
		if (c->cpu.cyc <= 0) event(c);
	}
}

void con_pages(struct console *c)
{
	c->cpu.ram = c->ram;
	c->spc.ram = c->aram;
	for (uint32_t p = 0; p < W65_PAGES; p++) {
		const uint32_t q = p & 2047, a = q << 13, bank = a >> 16, lo = a & 0xFFFF;
		const uint8_t *m = 0;
		bool w = true;
		if (bank == 0x7E || bank == 0x7F) m = c->ram + (a & 0x1FFFF);
		else if ((bank & 0x7F) < 0x40 && lo < 0x2000) m = c->ram;
#ifdef CON_LOROM
		else if (lo >= 0x8000) { m = c->rom + ((bank & 0x0F) << 15 | (lo & 0x7FFF)); w = false; }
#else
		else if ((bank & 0x7F) >= 0x40 || lo >= 0x8000) { m = c->rom + (a & 0x7FFFF); w = false; }
#endif
		c->cpu.rd[p] = m ? (uintptr_t)m - (p << 13) : 0;
		c->cpu.wr[p] = m && w ? (uintptr_t)m - (p << 13) : 0;
	}
}
void con_reset(struct console *c, const uint8_t *ipl)
{
	uint8_t *const ram = c->ram, *const vram = c->vram, *const aram = c->aram;
	const uint8_t *const rom = c->rom;
	memset(c, 0, sizeof *c);
	c->ram = ram; c->vram = vram; c->aram = aram; c->rom = rom;
	memset(ram, 0, 0x20000);
	memset(vram, 0, 0x10000);
	memset(aram, 0, 0x10000);
	con_pages(c);
	w65_reset(&c->cpu);
	memcpy(aram + 0xFFC0, ipl, 64);
	c->spc.rom = 1;
	c->spc.sp = 0xFD;
	c->spc.pc = (uint32_t)(ipl[62] | ipl[63] << 8);
	c->vtime = c->htime = 0x1FF;
	c->quot = 0x101;
	c->prod = 0xFE01;
#ifndef CON_LOROM
	smk_dsp_reset();
#endif
	plan(c);
}
