/* stune.h */
#include "stune.h"

#include <string.h>

#ifdef PICO_BUILD
#include "pico.h"
#define FAST __not_in_flash("stune")
#else
#define FAST
#endif

static uint64_t now(const struct stune *s) { return s->cycles + (uint64_t)(int64_t)(s->budget - s->spc.cyc); }
uint32_t stune_time(const struct stune *s) { return (uint32_t)(now(s) >> 5); }

/* As console.c's */
static void timer(struct stune *s, int i)
{
	const uint64_t t = now(s) >> (i == 2 ? 4 : 7);
	uint32_t n = (uint32_t)(t - s->timer[i].last);

	s->timer[i].last = t;
	if (!s->timer[i].on || !n) return;
	const uint32_t period = s->timer[i].target ? s->timer[i].target : 256;
	uint32_t first = (s->timer[i].target - s->timer[i].divider) & 0xFF;
	if (!first) first = 256;
	if (n < first) { s->timer[i].divider = (uint8_t)(s->timer[i].divider + n); return; }
	n -= first;
	s->timer[i].count = (s->timer[i].count + 1 + n / period) & 15;
	s->timer[i].divider = (uint8_t)(n % period);
}

uint32_t FAST spc_in(struct spc *p, uint32_t a)
{
	struct stune *const s = (struct stune *)p;

	switch (a) {
	case 0xF2: return s->adr;
	case 0xF3: {
		const uint8_t r = s->adr & 0x7F;
		if (r == 0x7C) return sdsp_endx(&s->chip, stune_time(s));
		if ((r & 15) == 8) return sdsp_envx(&s->chip, stune_time(s), r >> 4);
		return s->chip.reg[r];
	}
	case 0xF4: case 0xF5: case 0xF6: case 0xF7: return s->in[a - 0xF4];
	case 0xF8: case 0xF9: return p->ram[a];
	case 0xFD: case 0xFE: case 0xFF: {
		timer(s, (int)(a - 0xFD));
		const uint32_t n = s->timer[a - 0xFD].count;
		s->timer[a - 0xFD].count = 0;
		return n;
	}
	default: return 0;
	}
}

static void boot_rom(struct spc *p, bool on)
{
	uint8_t t[64];

	if (on == !!p->rom) return;
	memcpy(t, p->ram + 0xFFC0, 64);
	memcpy(p->ram + 0xFFC0, p->under, 64);
	memcpy(p->under, t, 64);
	p->rom = on;
}

void FAST spc_out(struct spc *p, uint32_t a, uint32_t v)
{
	struct stune *const s = (struct stune *)p;

	switch (a) {
	case 0xF1:
		for (int i = 0; i < 3; i++) {
			timer(s, i);
			if (!s->timer[i].on && v >> i & 1) s->timer[i].divider = s->timer[i].count = 0;
			s->timer[i].on = v >> i & 1;
		}
		if (v & 0x10) s->in[0] = s->in[1] = 0;
		if (v & 0x20) s->in[2] = s->in[3] = 0;
		boot_rom(p, v & 0x80);
		break;
	case 0xF2: s->adr = (uint8_t)v; break;
	case 0xF3:
		if (s->adr > 0x7F) break;
		s->out(stune_time(s), s->adr, (uint8_t)v);
		sdsp_write(&s->chip, stune_time(s), s->adr, (uint8_t)v);
		break;
	case 0xF4: case 0xF5: case 0xF6: case 0xF7: return;     /* to nobody */
	case 0xFA: case 0xFB: case 0xFC: timer(s, (int)(a - 0xFA)); s->timer[a - 0xFA].target = (uint8_t)v; break;
	}
	p->ram[a] = (uint8_t)v;
}

static void text(char to[33], const uint8_t *from)
{
	int n = 0;

	while (n < 32 && from[n]) { to[n] = from[n] >= 32 && from[n] < 127 ? (char)from[n] : ' '; n++; }
	while (n && to[n - 1] == ' ') n--;
	to[n] = 0;
}
static uint32_t digits(const uint8_t *p, int n)
{
	uint32_t v = 0;

	while (n-- && *p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
	return v;
}
/* Its length: as digits or as numbers, and the file doesn't say which */
static void lengths(struct stune *s, const uint8_t *f)
{
	bool numbers = false;

	for (int i = 0xA9; i < 0xB1; i++) numbers |= f[i] && (f[i] < '0' || f[i] > '9');
	/* (one digit alone could be a number; a number below 32 seconds has no digits in it) */
	if (numbers) {
		s->seconds = f[0xA9] | (uint32_t)f[0xAA] << 8;
		s->fade_ms = f[0xAC] | (uint32_t)f[0xAD] << 8 | (uint32_t)f[0xAE] << 16;
	} else {
		s->seconds = digits(f + 0xA9, 3);
		s->fade_ms = digits(f + 0xAC, 5);
	}
	text(s->artist, f + (numbers ? 0xB0 : 0xB1));
	if (s->seconds > 959) s->seconds = 0;
	if (s->fade_ms > 60000) s->fade_ms = 0;
}

bool stune_is(const uint8_t *f, size_t size) { return size >= 0x10180 && !memcmp(f, "SNES-SPC700 Sound File Data", 27); }

void stune_begin(struct stune *s, const uint8_t *f, const uint8_t *r, const uint8_t *under, uint8_t *ram)
{
	memset(s, 0, sizeof *s);
	if (f[0x23] == 26) {
		text(s->title, f + 0x2E);
		text(s->game, f + 0x4E);
		lengths(s, f);
	}
	s->spc.ram = ram;
	s->spc.pc = f[0x25] | (uint32_t)f[0x26] << 8;
	s->spc.a = f[0x27];
	s->spc.x = f[0x28];
	s->spc.y = f[0x29];
	s->spc.p = f[0x2A];
	s->spc.sp = f[0x2B];
	s->spc.rom = ram[0xF1] >> 7;
	if (s->spc.rom && under) memcpy(s->spc.under, under, 64);
	s->adr = ram[0xF2];
	memcpy(s->in, ram + 0xF4, 4);
	for (int i = 0; i < 3; i++) {
		s->timer[i].on = ram[0xF1] >> i & 1;
		s->timer[i].target = ram[0xFA + i];
		s->timer[i].count = ram[0xFD + i] & 15;
	}
	sdsp_reset(&s->chip, ram);
	for (int i = 0; i < 128; i++) if (i != 0x4C && i != 0x7C) sdsp_write(&s->chip, 0, (uint8_t)i, r[i]);
	sdsp_write(&s->chip, 0, 0x4C, r[0x4C]);
}

bool stune_load(struct stune *s, const uint8_t *f, size_t size, uint8_t *ram)
{
	if (!stune_is(f, size)) return false;
	memcpy(ram, f + 0x100, 0x10000);
	stune_begin(s, f, f + 0x10100, size >= STUNE_FILE ? f + 0x101C0 : NULL, ram);
	return true;
}

void stune_registers(struct stune *s)
{
	for (int i = 0; i < 128; i++) if (i != 0x4C && i != 0x6C && i != 0x7C) s->out(0, (uint8_t)i, s->chip.reg[i]);
	s->out(0, 0x6C, s->chip.reg[0x6C]);
	s->out(0, 0x4C, s->chip.reg[0x4C]);
}

void FAST stune_run(struct stune *s, uint32_t t)
{
	const int32_t n = (int32_t)(t - (uint32_t)(s->cycles >> 5)) * 32 - (int32_t)(s->cycles & 31);

	if (n <= 0) return;
	s->budget = s->spc.cyc = n;
	spc_run(&s->spc);
	s->cycles += (uint64_t)(int64_t)(s->budget - s->spc.cyc);
	s->budget = s->spc.cyc = 0;
}
