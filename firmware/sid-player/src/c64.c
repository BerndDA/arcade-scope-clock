/*
 * Minimal C64 environment for PSID/RSID playback. See c64.h.
 */
#include "c64.h"
#include "cpu6502.h"

#include <string.h>

#define INIT_BUDGET 4000000u /* cycles; RSID inits that never return stop here */
#define PLAY_BUDGET 200000u  /* about ten frames: anything longer is stuck */

#define PAL_HZ   985248u
#define NTSC_HZ  1022727u

enum play_mode { MODE_CALL, MODE_IRQ };

static uint8_t ram[0x10000];
/* Stub KERNAL: pages $EA, $FE and $FF hold code, everything else reads RTS */
static uint8_t rom_ea[256], rom_fe[256], rom_ff[256];
static struct cpu6502 cpu;

static uint32_t clock_hz, cycles_per_line, lines, frame_cycles;
static uint32_t period;
static uint32_t time_base; /* virtual time at the start of the current call */
static enum play_mode mode;
static uint16_t play_addr;
static bool play_set_bank;

static uint8_t vic_d011, vic_d012, vic_d01a;
static uint16_t cia_latch;
static bool cia_latch_set;
static uint8_t cia_icr_mask, cia_cra;

static uint8_t sid_regs[32];
static uint16_t freq_out[3];
static uint32_t lfsr = 0x7ffff8;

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
	sid_out(reg, val, cpu.cycles);
}

/* Frequency registers are rescaled from the tune clock to our PHI2. */
static void sid_write(uint8_t r, uint8_t v)
{
	sid_regs[r] = v;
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

/* ------------------------------------------------------------- memory */

static inline uint32_t now(void)
{
	return time_base + cpu.cycles;
}

static uint8_t io_read(uint16_t a)
{
	switch (a & 0xff00) {
	case 0xd000: case 0xd100: case 0xd200: case 0xd300: { /* VIC */
		uint32_t line = (now() / cycles_per_line) % lines;

		switch (a & 0x3f) {
		case 0x11: return (vic_d011 & 0x7f) | ((line & 0x100) ? 0x80 : 0);
		case 0x12: return line & 0xff;
		case 0x19: return (vic_d01a & 1) ? 0x81 : 0x00;
		case 0x1a: return vic_d01a | 0xf0;
		default: return 0;
		}
	}
	case 0xd400: case 0xd500: case 0xd600: case 0xd700: /* SID */
		switch (a & 0x1f) {
		case 0x19: case 0x1a: return 0xff; /* paddles */
		case 0x1b: /* OSC3: noise-ish */
			lfsr = (lfsr >> 1) ^ (-(lfsr & 1) & 0x400002u);
			return lfsr & 0xff;
		default: return 0;
		}
	case 0xdc00: /* CIA 1 */
		switch (a & 0x0f) {
		case 0x00: case 0x01: return 0xff; /* no keys, no joystick */
		case 0x04: case 0x05: {
			uint16_t cnt = cia_latch - (now() % ((uint32_t)cia_latch + 1));

			return (a & 1) ? (cnt >> 8) : (cnt & 0xff);
		}
		case 0x0d: return (cia_icr_mask & 1) ? 0x81 : 0x00;
		case 0x0e: return cia_cra;
		default: return 0;
		}
	default:
		return 0;
	}
}

static void io_write(uint16_t a, uint8_t v)
{
	switch (a & 0xff00) {
	case 0xd000: case 0xd100: case 0xd200: case 0xd300:
		switch (a & 0x3f) {
		case 0x11: vic_d011 = v; break;
		case 0x12: vic_d012 = v; break;
		case 0x1a: vic_d01a = v & 0x0f; break;
		default: break;
		}
		break;
	case 0xd400: case 0xd500: case 0xd600: case 0xd700:
		if ((a & 0x1f) <= 0x18) {
			sid_write(a & 0x1f, v);
		}
		break;
	case 0xdc00:
		switch (a & 0x0f) {
		case 0x04: cia_latch = (cia_latch & 0xff00) | v; cia_latch_set = true; break;
		case 0x05: cia_latch = (cia_latch & 0x00ff) | (v << 8); cia_latch_set = true; break;
		case 0x0d:
			if (v & 0x80) {
				cia_icr_mask |= v & 0x1f;
			} else {
				cia_icr_mask &= ~v;
			}
			break;
		case 0x0e: cia_cra = v; break;
		default: break;
		}
		break;
	default:
		break; /* colour RAM, CIA 2, expansion: ignored */
	}
}

static uint8_t rom_read(uint16_t a)
{
	switch (a >> 8) {
	case 0xea: return rom_ea[a & 0xff];
	case 0xfe: return rom_fe[a & 0xff];
	case 0xff: return rom_ff[a & 0xff];
	default: return 0x60;
	}
}

uint8_t c64_read(uint16_t a)
{
	if (a >= 0xd000) {
		uint8_t p = ram[1];

		if (a >= 0xe000) {
			return (p & 2) ? rom_read(a) : ram[a];
		}
		if ((p & 3) && (p & 4)) {
			return io_read(a);
		}
	}
	return ram[a];
}

void c64_write(uint16_t a, uint8_t v)
{
	if (a >= 0xd000 && a < 0xe000) {
		uint8_t p = ram[1];

		if ((p & 3) && (p & 4)) {
			io_write(a, v);
			return;
		}
	}
	ram[a] = v;
}

/* --------------------------------------------------------------- KERNAL */

static void rom_put(uint16_t addr, const uint8_t *code, size_t n)
{
	uint8_t *page = (addr >> 8) == 0xea ? rom_ea : (addr >> 8) == 0xfe ? rom_fe : rom_ff;

	memcpy(&page[addr & 0xff], code, n);
}

static void build_rom(void)
{
	static const uint8_t irq_entry[] = {0x48, 0x8a, 0x48, 0x98, 0x48, 0x6c, 0x14, 0x03};
	static const uint8_t irq_exit[] = {0x68, 0xa8, 0x68, 0xaa, 0x68, 0x40};
	static const uint8_t ea7e[] = {0xad, 0x0d, 0xdc};      /* LDA $DC0D, falls into $EA81 */
	static const uint8_t ea31[] = {0x4c, 0x7e, 0xea};      /* JMP $EA7E */
	static const uint8_t rti[] = {0x40};
	static const uint8_t vectors[] = {0x43, 0xfe, 0xe2, 0xfc, 0x48, 0xff};

	/* every other KERNAL call just returns */
	memset(rom_ea, 0x60, sizeof(rom_ea));
	memset(rom_fe, 0x60, sizeof(rom_fe));
	memset(rom_ff, 0x60, sizeof(rom_ff));
	rom_put(0xff48, irq_entry, sizeof(irq_entry));
	rom_put(0xea31, ea31, sizeof(ea31));
	rom_put(0xea7e, ea7e, sizeof(ea7e));
	rom_put(0xea81, irq_exit, sizeof(irq_exit));
	rom_put(0xfebc, irq_exit, sizeof(irq_exit));
	rom_put(0xfe43, rti, 1);
	rom_put(0xfe47, rti, 1);
	rom_put(0xfe66, rti, 1);
	rom_put(0xfffa, vectors, sizeof(vectors));
}

/* ---------------------------------------------------------------- calls */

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

/* Returns true if the routine returned, to the sentinel at $0000. */
static bool run(uint16_t addr, uint8_t a, uint32_t budget, bool irq)
{
	cpu.sp = 0xff;
	cpu.jammed = 0;
	cpu.cycles = 0;
	if (irq) {
		cpu_push(&cpu, 0x00);
		cpu_push(&cpu, 0x00);
		cpu_push(&cpu, (cpu.p & ~FLAG_B) | FLAG_U);
		cpu.p |= FLAG_I;
	} else {
		cpu_push(&cpu, 0xff); /* RTS adds one: $FFFF + 1 = $0000 */
		cpu_push(&cpu, 0xff);
		cpu.x = 0;
		cpu.y = 0;
	}
	cpu.a = a;
	cpu.pc = addr;
	while (cpu.pc != 0x0000) {
		if (cpu.jammed || cpu.cycles >= budget) {
			return false;
		}
		cpu_step(&cpu);
	}
	return true;
}

static uint16_t irq_vector(void)
{
	return c64_read(0xfffe) | (c64_read(0xffff) << 8);
}

uint8_t *c64_reset(void)
{
	memset(ram, 0, sizeof(ram));
	/* Memory as the KERNAL leaves it after boot; the tune may load over it */
	ram[0] = 0x2f;
	ram[1] = 0x37;
	ram[0x0314] = 0x31; ram[0x0315] = 0xea;
	ram[0x0316] = 0x66; ram[0x0317] = 0xfe;
	ram[0x0318] = 0x47; ram[0x0319] = 0xfe;
	return ram;
}

int c64_start(const struct sid_tune *t, int song)
{
	bool ntsc = ((t->flags >> 2) & 3) == 2;
	bool returned;
	uint32_t speed_bit;

	build_rom();
	memset(&cpu, 0, sizeof(cpu));
	cpu.p = FLAG_U | FLAG_I;

	clock_hz = ntsc ? NTSC_HZ : PAL_HZ;
	cycles_per_line = ntsc ? 65 : 63;
	lines = ntsc ? 263 : 312;
	frame_cycles = cycles_per_line * lines;
	time_base = 0;

	/* I/O state as the KERNAL leaves it after boot */
	ram[0x02a6] = ntsc ? 0 : 1;
	vic_d011 = 0x1b;
	vic_d012 = 0;
	vic_d01a = 0;
	cia_latch = ntsc ? 0x4295 : 0x4025;
	cia_latch_set = false;
	cia_icr_mask = 0x01;
	cia_cra = 0x01;

	memset(sid_regs, 0, sizeof(sid_regs));
	memset(freq_out, 0, sizeof(freq_out));

	if (song < 1 || song > t->songs) {
		song = t->start_song;
	}
	speed_bit = (t->speed >> (song - 1 > 31 ? 31 : song - 1)) & 1;

	ram[1] = t->rsid ? 0x37 : bank_for(t->init);
	returned = run(t->init, song - 1, INIT_BUDGET, false);
	time_base += cpu.cycles;

	if (!t->rsid && t->play != 0) {
		mode = MODE_CALL;
		play_addr = t->play;
		play_set_bank = true;
		if (speed_bit) {
			period = (uint32_t)cia_latch + 1;
		} else {
			period = frame_cycles;
		}
	} else {
		/* The init installed an interrupt handler: call it at its rate */
		mode = MODE_IRQ;
		play_set_bank = false;
		if ((vic_d01a & 1) && !(cia_icr_mask & 1)) {
			period = frame_cycles;
		} else if (cia_icr_mask & 1) {
			period = (uint32_t)cia_latch + 1;
		} else {
			period = frame_cycles;
		}
	}
	if (period < 1000) {
		period = frame_cycles; /* nonsense timer value */
	}
	(void)cia_latch_set;
	(void)vic_d012;
	return (returned || t->rsid) ? 0 : -1;
}

int c64_play(void)
{
	bool ok;

	if (mode == MODE_CALL) {
		if (play_set_bank) {
			ram[1] = bank_for(play_addr);
		}
		ok = run(play_addr, 0, PLAY_BUDGET, false);
	} else {
		ok = run(irq_vector(), 0, PLAY_BUDGET, true);
	}
	time_base += period;
	return ok ? 0 : -1;
}

uint32_t c64_period_cycles(void)
{
	return period;
}

uint32_t c64_clock_hz(void)
{
	return clock_hz;
}

const char *c64_mode_name(void)
{
	return mode == MODE_CALL ? "play call" : "IRQ handler";
}
