/*
 * The SID board's bus, see sid_bus.h.
 *
 * The emulator runs ahead (tunes.c: 25 ms) and queues each write with its
 * due time. A hardware alarm fires at the oldest one; its handler sends all
 * that are due and sets the alarm for the next. One write takes about 4 us:
 * 16 bits at 10 MHz, the latch, then CS# low for 2 us (always a whole PHI2
 * cycle, whose falling edge stores the value).
 *
 * SID_BUS=SIDKICK (SID_KICK, SID_KICK_SOCKET): the SIDKick in the SID board's
 * socket. The board's 595s, but the SIDKick's PHI2, a write for exactly one of
 * its cycles, and silence by writing 0s: its RES# stays high (below). It counts
 * RES# in PHI2 cycles, so the low level while the Pico boots, without PHI2,
 * does nothing.
 *
 * SID_BUS_PARALLEL (make sidkick): no 595s. A SIDKick pico (an RP2040/RP2350
 * SID replacement) is wired straight to a bare Pico 2 W's free pins, the ones
 * the circle generator's output leaves (it keeps GP2-8 and GP16-19):
 *   D0 GP0, D1 GP1, D2-D7 GP9-GP14, A0 GP15, A1 GP22, A2 GP26, A3 GP27,
 *   A4 GP28, PHI2 GP20, CS# GP21; R/W to GND, RES# open.
 * The SIDKick polls the bus once per PHI2 cycle, a little after the rising
 * edge, and reads the data again shortly after; it steps its emulation per
 * PHI2 cycle but paces the audio for its configured PAL clock (985248 Hz).
 * So PHI2 runs at 150 MHz / 152 = 986842 Hz here, and the emulator rescales
 * the frequencies to that (C64_OUT_CLOCK_HZ). Its RES# doesn't reset the SID:
 * held low for 2500 cycles it reboots the SIDKick, for seconds it changes its
 * timing or restores the factory settings. So it isn't driven.
 *
 * Its commands, from its source (frntc/SIDKick-pico, Source/SKpico.c; not
 * documented elsewhere), all write-only: $FF to $D41F opens the config mode
 * for 25 ms, $D41E = n points at config byte 64 n (224 + n: byte n), $D41D writes it and goes on to the next, $FE to $D41D
 * applies them ($FF would also write its flash). $FC to $D41F: DAC mode,
 * each write to $D418 an unsigned 8-bit sample, held until the next (its
 * SID emulation is off meanwhile). $FA: back to the SID, but it then emulates
 * all the cycles since $FC in one go, so after some minutes of radio it
 * hangs for minutes. So out of the DAC mode with $F9 instead (v0.22 on,
 * only in the mono DAC mode): it restarts, see restart() below.
 *
 * Its LED: config byte 51, 0 dark, 1 its colours (the default), 2 and 3 one colour. In none of its papers or
 * published sources: found in the code of 0.31 beta, whose sound loop reads the byte itself every 1024 samples. So
 * written is enough, nothing is applied ($FE, which would take a while), and samples can go on right behind it.
 * $F9 leaves it as it is.
 */
#include "sid_bus.h"
#include "sfile.h"
#include "slink.h"

#include <string.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#ifdef SID_KICK_SOCKET
#define SID_BUS_WIRE    /* the SIDKick's wire back */
#endif
#define PHI2_WRAP 151   /* the SIDKick: 152 clocks a cycle, 986842 Hz */

#ifdef SID_BUS_PARALLEL

#define PIN_PHI2 20
#define PIN_CS   21

static const uint8_t PIN_D[8] = {0, 1, 9, 10, 11, 12, 13, 14};
static const uint8_t PIN_A[5] = {15, 22, 26, 27, 28};
static uint32_t d_bits[256], a_bits[32], bus_mask;

static void __no_inline_not_in_flash_func(bus_write)(uint8_t reg, uint8_t val)
{
	reg &= 0x1F;
	gpio_put_masked(bus_mask, a_bits[reg] | d_bits[val]);
	busy_wait_at_least_cycles(15);        /* 100 ns setup */
	gpio_put(PIN_CS, 0);
	busy_wait_at_least_cycles(210);       /* 1.4 us: past one rising edge plus the SIDKick's sampling delays */
	gpio_put(PIN_CS, 1);
	busy_wait_at_least_cycles(45);        /* 300 ns hold: it reads the data a little after CS# */
}

#else

#define PIN_PHI2 20
#define PIN_CS   21
#define PIN_OE   22
#define PIN_SCK  26
#define PIN_SER  27
#define PIN_RCLK 28
#define PIN_BACK SID_BUS_BACK

/* The upper byte's control bits; below them the register number */
#define CTL_AMP_EN (1u << 14)
#define CTL_RES_N  (1u << 13)

static uint16_t ctl;
static volatile bool amp_off;   /* the menu's SPEAKER OFF: AMP_EN stays low */

static void __not_in_flash_func(shift_out)(uint16_t word)
{
	gpio_put(PIN_RCLK, 0);
	spi_write16_blocking(spi1, &word, 1);   /* returns when the last bit is out */
	gpio_put(PIN_RCLK, 1);                  /* rising edge: the 595s latch the word */
}

#ifdef SID_KICK_SOCKET
/* CS# low from within PHI2's low half to the next low half, as in a C64: the SIDKick, which looks
 * once per cycle after the rising edge, takes the write exactly once. Twice would matter for a
 * config byte: its address counts up with each */
static void __not_in_flash_func(strobe)(void)
{
	io_ro_32 *ctr = &pwm_hw->slice[pwm_gpio_to_slice_num(PIN_PHI2)].ctr;   /* high below half, then low */
	const uint32_t half = (PHI2_WRAP + 1) / 2;
	uint32_t c;

	do c = *ctr; while (c < half || c > PHI2_WRAP - 20);   /* low, and 130 ns or more to go */
	gpio_put(PIN_CS, 0);
	while (*ctr >= half) {}
	while (*ctr < half) {}
	gpio_put(PIN_CS, 1);   /* the 595s hold the data until the next word */
}
#endif

/* Never inlined: in a caller in the flash it would run from there, and a wait for the flash between PHI2's look and CS#
 * lost a write in 100,000 (2027-01-01) */
static void __no_inline_not_in_flash_func(bus_write)(uint8_t reg, uint8_t val)
{
	shift_out((uint16_t)(ctl | (reg & 0x1Fu) << 8 | val));
#ifdef SID_KICK_SOCKET
	strobe();
#else
	gpio_put(PIN_CS, 0);
	busy_wait_at_least_cycles(2 * 150);   /* 2 us at 150 MHz */
	gpio_put(PIN_CS, 1);
#endif
}

#endif

static uint8_t shadow[0x19];    /* each register's last value sent, or kept back while muted */
static volatile bool muted;     /* the menu's SOUND OFF */

static void __not_in_flash_func(write_reg)(uint8_t reg, uint8_t val)
{
#ifdef SID_KICK
	if (reg > 0x18 && !(reg & SID_BUS_CMD)) return;   /* no tune reaches the SIDKick's commands ($D41F = $FF: the config mode) */
#endif
	if (reg <= 0x18) {
		shadow[reg] = val;
		if (muted) return;
	}
	bus_write(reg, val);
}
/* All registers, the gates after their envelopes */
static void __not_in_flash_func(write_all)(const uint8_t *val)
{
	for (uint8_t r = 0; r <= 0x18; r++) if (r % 7 != 4 || r > 0x12) write_reg(r, val[r]);
	for (uint8_t r = 4; r <= 0x12; r += 7) write_reg(r, val[r]);
}

#ifndef QSIZE
#define QSIZE 2048   /* a power of two; a digi tune queues a few hundred in 25 ms, @digi 800 (32 kHz) */
#endif

static struct {
	uint32_t due;
	uint8_t reg, val;
} q[QSIZE];
static volatile uint32_t q_head, q_tail;   /* head: next to send (the alarm); tail: next free (the main loop) */
static volatile bool armed;                /* the alarm will come: it has writes to send */
static int alarm = -1;

/* The alarm's hardware. On the Pico by its registers, from the RAM: the SDK's own code lies in the flash, and with 44,100
 * samples a second its waits for the flash, busy with Wi-Fi, took core 1 the time for the beam's refill (VIDEO).
 * Called locked. Times: the low 32 bits, less than half an hour ahead */
static void on_alarm(uint alarm_num);
#if PICO_ON_DEVICE
/* True: that time has passed, no alarm comes */
static bool __not_in_flash_func(alarm_set)(uint32_t t)
{
	const uint32_t bit = 1u << alarm;

	timer_hw->intr = bit;
	timer_hw->alarm[alarm] = t;                       /* arms it */
	if ((int32_t)(time_us_32() - t) < 0) return false;
	timer_hw->armed = bit;                            /* passed, perhaps before it was armed: off again */
	timer_hw->intr = bit;
	return true;
}
static void __not_in_flash_func(alarm_cancel)(void)
{
	timer_hw->armed = 1u << alarm;
	timer_hw->intr = 1u << alarm;
}
/* (One that is pending although cancelled does no harm: send_due() looks what is due) */
static void __not_in_flash_func(alarm_irq)(void) { on_alarm((uint)alarm); }
static void alarm_start(void)
{
	const uint irq = hardware_alarm_get_irq_num((uint)alarm);

	alarm_cancel();
	irq_set_exclusive_handler(irq, alarm_irq);
	hw_set_bits(&timer_hw->inte, 1u << alarm);
	irq_set_enabled(irq, true);
}
#else   /* the host tests' */
static bool alarm_set(uint32_t t)
{
	const uint64_t now = time_us_64();
	return hardware_alarm_set_target((uint)alarm, from_us_since_boot(now + (uint64_t)(int64_t)(int32_t)(t - (uint32_t)now)));
}
static void alarm_cancel(void) { hardware_alarm_cancel((uint)alarm); }
static void alarm_start(void) { hardware_alarm_set_callback((uint)alarm, on_alarm); }
#endif
static volatile struct sid_bus_stats stats;

/* The queue and the bus under a spin lock, interrupts off on this core: the alarm's interrupt may run on
 * the other core (sid_bus_irq_here; VECTREX gives it to core 1) */
static spin_lock_t *bus_lock;
static inline uint32_t lock(void)
{
	if (!bus_lock) bus_lock = spin_lock_init((uint)spin_lock_claim_unused(true));   /* (the first call: core 0, before the alarm) */
	return spin_lock_blocking(bus_lock);
}
static inline void unlock(uint32_t irq) { spin_unlock(bus_lock, irq); }
static volatile bool held;        /* the SIDKick applies a new model: nothing goes out until hold_us */
static volatile uint64_t hold_us;
#define MODEL_HOLD_US 10000       /* a guess: its source doesn't say how long applying takes */
#ifdef SID_KICK
static volatile int model = -1;   /* the chip it was told to emulate; unknown: sent the next time */

/* Its restart, the way out of the DAC mode. Nothing can be read back, so it gets RESTART_US. What is
 * written meanwhile isn't queued: `image` keeps each register's last value, and the alarm sends that
 * when it is up again, after the chip. A tune or an effect goes on as if it had played all along */
#define RESTART_US 500000         /* a guess, on the safe side: it unpacks its tables at each start */
#define SNES_US 650000            /* the same for the SNES' sound chip: its loader, then that */
#ifndef SID_BUS_SNES
#define SID_BUS_SNES false        /* true: the SNES' sound chip from the start (../../../kart) */
#endif
static volatile bool snes = SID_BUS_SNES, want_snes = SID_BUS_SNES;   /* what it was started as; what it shall be */
static volatile enum { UP, RESTARTING, CHIP_SENT, TAKEN } kick;    /* TAKEN: sid_bus_take */
static volatile uint64_t kick_us; /* when the next step is due */
static volatile enum sid_bus_does does;
static volatile bool in_dac;      /* it got $FC */
static volatile bool image_dac;   /* the DAC mode is wanted again */
static uint8_t image[0x19];
static uint64_t begun_us;         /* its last restart */
static bool snes_too;             /* the SNES' sound chip hasn't been told to restart yet */
#define SNES_TOO_US 5000          /* it is, so long after the SIDKick's own firmware */

#ifdef SID_BUS_WIRE
static struct sback_rx back_rx;
static struct sback back;         /* what it said last, */
static bool more;                 /* its firmware has songs and samples */
static uint64_t back_us;          /* and when; 0: nothing since its restart */
#define SNES_TRIES 3              /* so often it is started anew if it doesn't say it is the SNES' sound chip */
static uint8_t tries = SNES_TRIES;

static volatile uint8_t loud = SID_BUS_LOUDEST;
_Static_assert(SID_BUS_LOUDEST == SLINK_LOUDEST, "the same steps");
static void __not_in_flash_func(send_loud)(void) { write_reg(SID_BUS_CMD | 0x1F, (uint8_t)(SLINK_LOUD | loud)); }

/* What came on the wire back (locked). True: it said something */
static bool __not_in_flash_func(listen)(void)
{
	bool said = false;

	while (uart_is_readable(uart0)) {
		const uint32_t c = uart_get_hw(uart0)->dr;
		if (c & (UART_UARTDR_FE_BITS | UART_UARTDR_BE_BITS)) continue;
		if (sback_heard(&back_rx, (uint8_t)c, &back)) said = true;
	}
	if (said) {
		back_us = time_us_64();
		more = back.more;
		if (snes && kick == UP && back.volume && back.volume != loud + 1) send_loud();   /* it got lost, or it started anew */
	}
	return said;
}
#endif

static bool chip8580;             /* the chip last asked for, also for the viewer */
#ifndef SID_BUS_WIRE
static volatile uint8_t loud = SID_BUS_LOUDEST;
#endif
static volatile bool loud_told;   /* its volume was changed: from then on it goes along with the chip */
static volatile bool loud_due;    /* it wasn't heard: before the next write */
static void __not_in_flash_func(send_model)(void)
{
	write_reg(SID_BUS_CMD | 0x1F, 0xFF);   /* the config mode */
	write_reg(SID_BUS_CMD | 0x1E, 0x00);   /* config byte 0: the first SID's type */
	write_reg(SID_BUS_CMD | 0x1D, model == 1 || (model < 0 && chip8580) ? 1 : 0);
	if (loud_told) {
		write_reg(SID_BUS_CMD | 0x1D, 12);     /* 1 and 2, its digi boost and its registers read: as it has them */
		write_reg(SID_BUS_CMD | 0x1D, 1);
		write_reg(SID_BUS_CMD | 0x1D, loud);
		loud_due = false;
	}
	write_reg(SID_BUS_CMD | 0x1D, 0xFE);   /* apply, and out of the config mode */
}

/* Its LED (locked): dark or not. Only its own firmware has these commands */
static volatile bool dac_dark;    /* wanted in the DAC mode, */
static volatile bool sid_dark;    /* and as the SID */
static volatile int led = -1;     /* what it was told: 1 on, 0 dark; -1 unknown, it may be dark from before the clock's restart */
/* The config bytes from 31 on, as far as its LED's, 51: the others at their defaults (its filters), which it has.
 * $D41E chooses 64 of them at a time, and byte n (up to 31) only by 224 + n; each write to $D41D goes on to the next */
#define LED_FROM 31
static const uint8_t __not_in_flash("sid_bus") led_config[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0x01, 0, 0x34, 0, 0, 0x37, 0xAA, 0, 0x01, 0x0A, 0xA0};
_Static_assert(LED_FROM + sizeof led_config == 51, "the LED's byte comes next");
static void __no_inline_not_in_flash_func(send_led)(bool dark)   /* (three callers, and Doom has no RAM to spare) */
{
	if (snes || led == !dark) return;
	led = !dark;
	for (uint i = 0; i < sizeof led_config + 4; i++) {
		const uint n = i - 2;
		uint8_t reg = SID_BUS_CMD | 0x1D, val = dark ? 0 : 1;           /* n == sizeof led_config: the LED's */

		if (i == 0) { reg = SID_BUS_CMD | 0x1F; val = 0xFF; }           /* the config mode */
		else if (i == 1) { reg = SID_BUS_CMD | 0x1E; val = 224 + LED_FROM; }
		else if (n < sizeof led_config) val = led_config[n];
		else if (n > sizeof led_config) { reg = SID_BUS_CMD | 0x1F; val = 0; }   /* no command there: only out of the config mode, which would swallow the next write */
		write_reg(reg, val);
	}
}

/* With interrupts off, the queue empty */
static void restart(void)
{
#ifndef SID_BUS_PARALLEL
	ctl &= (uint16_t)~CTL_AMP_EN;          /* the speaker off, against the pop */
#endif
	/* $FC, $F9 only sets its firmware up anew (0.30), its loader isn't asked. $FB in the config mode starts the whole
	 * chip anew. The SNES' sound chip, should it be there already, goes by the other two, but later (kick_up): right
	 * behind the first two they overtook them, its own firmware set itself up anew and the loader wasn't asked */
	if (snes) {
		write_reg(SID_BUS_CMD | 0x1F, 0xFF);
		write_reg(SID_BUS_CMD | 0x1F, 0xFB);
	} else {
		write_reg(SID_BUS_CMD | 0x1F, 0xFC);   /* it obeys $F9 only in the DAC mode */
		write_reg(SID_BUS_CMD | 0x1F, 0xF9);
	}
	snes_too = snes;
	in_dac = image_dac = false;
	memset(image, 0, sizeof image);
	model = -1;                            /* it starts with the chip in its flash */
	held = false;
	kick = RESTARTING;
	begun_us = time_us_64();
#ifdef SID_BUS_WIRE
	listen();
	back_us = 0;
#endif
	kick_us = time_us_64() + (snes ? SNES_US : RESTART_US);
	armed = true;
	alarm_set((uint32_t)(snes ? time_us_64() + 500 : kick_us));
}

/* The same, but what it had to know when it is up stays */
static void restart_same(const uint8_t *regs, bool dac, int chip)
{
	uint8_t was[sizeof image];

	memcpy(was, regs, sizeof was);
	restart();
	memcpy(image, was, sizeof image);
	image_dac = dac;
	model = chip;
}

/* The alarm: the next step, if it is due. False: not up yet, the alarm is set */
static bool __not_in_flash_func(kick_up)(void)
{
	if (kick == TAKEN) return false;       /* (an alarm that was pending) */
	while (kick != UP) {
		const uint64_t now = time_us_64();
#ifdef SID_BUS_WIRE
		/* It says it is up. (One that didn't start anew has been up for longer than that: the one before, in its last
		 * moment, or one in the RAM, which doesn't obey) */
		if (snes && kick == RESTARTING && now < kick_us && listen() && back.up_ms < (uint32_t)((now - begun_us) / 1000)) kick_us = now;
#endif
		if (now < kick_us) {
			uint64_t next = kick_us;
			/* Beside its firmware it may have the SNES' sound chip: its loader looks for this word while it starts
			 * (../../../sidkick). Again and again, a letter each half millisecond; without a loader these are no commands */
			if (snes && kick == RESTARTING) {
				static uint8_t n;
				if (snes_too && now - begun_us >= SNES_TOO_US) {
					snes_too = false;
					write_reg(SID_BUS_CMD | 0x1F, 0xFC);
					write_reg(SID_BUS_CMD | 0x1F, 0xF9);
				}
				write_reg(SID_BUS_CMD | (uint8_t)(0x19 + n), (uint8_t)"SNES"[n]);
				n = (n + 1) & 3;
				if (now + 500 < next) next = now + 500;
			}
			if (!alarm_set((uint32_t)next)) return false;
			continue;
		}
#ifdef SID_BUS_WIRE
		if (kick == RESTARTING && snes && want_snes && !back_us && tries) {   /* it hasn't become the SNES' sound chip */
			tries--;
			restart_same(image, image_dac, model);
			return false;
		}
#endif
		if (kick == RESTARTING) {
			write_reg(SID_BUS_CMD | 0x1F, 0xFA);   /* only for one older than v0.22, which didn't restart */
			led = -1;
			send_led(sid_dark);
			if (model >= 0 || (loud_told && !snes)) send_model();   /* last: it hears nothing while it applies that */
			kick = CHIP_SENT;
			kick_us = time_us_64() + MODEL_HOLD_US;
			continue;
		}
		if (want_snes != snes) {   /* asked for meanwhile: it wouldn't have heard it */
			snes = want_snes;
			restart_same(image, image_dac, model);
			return false;
		}
#ifndef SID_BUS_PARALLEL
		if (!amp_off && !muted) ctl |= CTL_AMP_EN;   /* goes out with the next write */
#endif
		if (image_dac) {
			send_led(dac_dark);
			write_reg(SID_BUS_CMD | 0x1F, 0xFC);
			write_reg(0x18, image[0x18]);   /* a sample */
			in_dac = true;
		} else {
			write_all(image);
		}
		kick = UP;
#ifdef SID_BUS_WIRE
		if (snes) send_loud();
#endif
	}
	return true;
}
#endif

/* Send what is due, then wait for the next (locked) */
static void __not_in_flash_func(send_due)(void)
{
#ifdef SID_KICK
	if (!kick_up()) return;
#endif
	for (;;) {
		uint32_t h = q_head;
		if (h == q_tail) {   /* empty: sid_bus_queue() sets the alarm again */
			armed = false;
			return;
		}
		uint32_t now = time_us_32(), due = q[h % QSIZE].due;
		if (held) {
			if (time_us_64() >= hold_us) held = false;
			else if ((int32_t)((uint32_t)hold_us - due) > 0) due = (uint32_t)hold_us;
		}
		if ((int32_t)(due - now) > 1) {
			/* Not yet: wake then. If it passed meanwhile, the call says so: go on */
			if (!alarm_set(due)) return;
			continue;
		}
#ifdef SID_KICK
		if (q[h % QSIZE].reg == (SID_BUS_CMD | 0x1F) && q[h % QSIZE].val == 0xFC) {
			send_led(dac_dark);
			in_dac = true;
		}
		if (loud_due && !in_dac && !held && !snes) {
			send_model();
			hold_us = time_us_64() + MODEL_HOLD_US;
			held = true;
			continue;
		}
		/* Samples whose successor is due, too (the main loop was held up): only the last one goes out. All of them in one
		 * go, 4 us each, held up the beam's refill on core 1: VIDEO's blocks last 0.5 ms, then the DMA sent what lies behind them */
		const uint32_t nx = h + 1;
		const uint8_t sample = does == SID_BUS_SAMPLES ? SID_BUS_CMD | SFILE_SAMPLE : 0;
		const bool stale = sample ? (q[h % QSIZE].reg & 0xF8) == sample && nx != q_tail && (q[nx % QSIZE].reg & 0xF8) == sample && (int32_t)(now - q[nx % QSIZE].due) > 1000 : in_dac && q[h % QSIZE].reg == 0x18 && nx != q_tail && q[nx % QSIZE].reg == 0x18 && (int32_t)(q[nx % QSIZE].due - now) <= 0;
		if (!in_dac && !held) send_led(sid_dark);   /* (not heard while it applied its chip; mostly nothing to do) */
		if (!stale)
#endif
		write_reg(q[h % QSIZE].reg, q[h % QSIZE].val);
		uint32_t late = now - due;
		if ((int32_t)late > 0 && late > stats.late_max) stats.late_max = late;
		stats.writes++;
		q_head = h + 1;
	}
}

/* The alarm */
static void __not_in_flash_func(on_alarm)(uint alarm_num)
{
	uint32_t irq = lock();
	(void)alarm_num;
#if PICO_ON_DEVICE
	timer_hw->intr = 1u << alarm_num;
#endif
	send_due();
	unlock(irq);
}

void sid_bus_irq_here(bool on) { irq_set_enabled(hardware_alarm_get_irq_num((uint)alarm), on); }

void beam_core1_call(void (*f)(void));   /* beam.h, whose pins have the names of ours */

/* On core 1: before the beam's refill, which takes up to 66 us of its 1 ms: samples can't wait that long */
static void core1_take(void)
{
	irq_set_priority(hardware_alarm_get_irq_num((uint)alarm), PICO_HIGHEST_IRQ_PRIORITY);
	sid_bus_irq_here(true);
}
static void core1_drop(void)
{
	sid_bus_irq_here(false);
	irq_set_priority(hardware_alarm_get_irq_num((uint)alarm), PICO_DEFAULT_IRQ_PRIORITY);
}

/* (an alarm in between stays pending for the core that takes over) */
void sid_bus_core1(bool on)
{
	if (on) sid_bus_irq_here(false);
	beam_core1_call(on ? core1_take : core1_drop);
	if (!on) sid_bus_irq_here(true);
}

/* Locked for a moment: the alarm may run on this core or the other */
bool __not_in_flash_func(sid_bus_queue)(uint32_t due_us, uint8_t reg, uint8_t val)
{
	uint32_t irq = lock();
#ifdef SID_KICK
	if (kick != UP) {
		if (reg <= 0x18) image[reg] = val;
		else if (reg == (SID_BUS_CMD | 0x1F) && val == 0xFC) image_dac = true;
		unlock(irq);
		return true;
	}
#endif
	uint32_t t = q_tail, n = t - q_head;
	bool ok = n < QSIZE;

	if (ok) {
		q[t % QSIZE].due = due_us;
		q[t % QSIZE].reg = reg;
		q[t % QSIZE].val = val;
		q_tail = t + 1;
		if (n + 1 > stats.queued_max) stats.queued_max = n + 1;
		if (!armed) {   /* the alarm had nothing: start it */
			armed = true;
			if (alarm_set(time_us_32() + 2)) send_due();
		}
	} else {
		stats.dropped++;
	}
	unlock(irq);
	return ok;
}

uint32_t sid_bus_queued(void) { return q_tail; }
void sid_bus_look(uint32_t n, uint32_t *due_us, uint8_t *reg, uint8_t *val)
{
	*due_us = q[n % QSIZE].due;
	*reg = q[n % QSIZE].reg;
	*val = q[n % QSIZE].val;
}

void sid_bus_flush(void)
{
	uint32_t irq = lock();
#ifdef SID_KICK
	if (kick != UP) {   /* still restarting: it comes up silent */
		memset(image, 0, sizeof image);
		image_dac = false;
		unlock(irq);
		return;
	}
#endif
	alarm_cancel();
	armed = false;
	q_head = q_tail;
#ifdef SID_KICK
	if (in_dac) {
		restart();
		unlock(irq);
		return;
	}
	if (!snes) for (uint8_t r = 0; r <= 0x18; r++) write_reg(r, 0);   /* no reset line: all registers 0, silent */
#ifdef SID_KICK_SOCKET
	model = -1;          /* the board has its own supply: the SIDKick may have started anew meanwhile */
#endif
#else
	ctl &= ~CTL_RES_N;   /* reset: all registers 0, silent */
	shift_out(ctl);
	memset(shadow, 0, sizeof shadow);
	busy_wait_us(20);    /* more than ten PHI2 cycles */
	ctl |= CTL_RES_N;
	shift_out(ctl);
#endif
	unlock(irq);
}

void sid_bus_restart(void)
{
#ifdef SID_KICK
	uint32_t irq = lock();
	if (kick == UP) {
		alarm_cancel();
		q_head = q_tail;
		restart();
	}
	unlock(irq);
#else
	sid_bus_flush();
#endif
}

void sid_bus_snes(bool on)
{
#ifdef SID_KICK
	uint32_t irq = lock();
	want_snes = on;
	does = SID_BUS_CHIP;
#ifdef SID_BUS_WIRE
	tries = SNES_TRIES;
#endif
	if (alarm < 0) snes = on;         /* before sid_bus_init: that starts it so */
	else if (kick == UP && snes != on) {   /* (else kick_up does it) */
		alarm_cancel();
		q_head = q_tail;
		snes = on;
		restart();
	}
	unlock(irq);
#else
	(void)on;
#endif
}

bool sid_bus_up(void)
{
#ifdef SID_KICK
	return kick == UP && snes == want_snes;
#else
	return true;
#endif
}

void sid_bus_does(enum sid_bus_does d)
{
#ifdef SID_KICK
	does = d;
#else
	(void)d;
#endif
}
bool sid_bus_more(void)
{
#ifdef SID_BUS_WIRE
	return more;
#else
	return false;
#endif
}

bool sid_bus_is_snes(void)
{
#ifdef SID_BUS_WIRE
	return want_snes;
#else
	return false;           /* or it can't say anything */
#endif
}

bool sid_bus_back(struct sback *b)
{
#ifdef SID_BUS_WIRE
	uint32_t irq = lock();
	listen();
	const bool there = snes && back_us && time_us_64() - back_us < 100000;
	if (b) *b = back;
	unlock(irq);
	return there;
#else
	(void)b;
	return false;
#endif
}

#ifdef SID_BUS_WIRE
bool sid_bus_wired(void) { return true; }
bool sid_bus_take(void)
{
	uint32_t irq = lock();
	const bool ok = kick == UP && !snes && !want_snes && !in_dac;
	if (ok) {
		alarm_cancel();
		armed = false;
		q_head = q_tail;
		held = false;
		kick = TAKEN;
#ifndef SID_BUS_PARALLEL
		ctl &= (uint16_t)~CTL_AMP_EN;   /* goes out with the first write */
#endif
	}
	unlock(irq);
	return ok;
}
void sid_bus_raw(uint8_t reg, uint8_t val)
{
	uint32_t irq = lock();          /* no interrupt in a write: it has to last one cycle of PHI2 */
	if (kick == TAKEN) bus_write(reg, val);
	unlock(irq);
}
int sid_bus_heard(void)
{
	while (uart_is_readable(uart0)) {
		const uint32_t c = uart_get_hw(uart0)->dr;
		if (!(c & (UART_UARTDR_FE_BITS | UART_UARTDR_BE_BITS))) return (int)(c & 0xFF);
	}
	return -1;
}
void sid_bus_give(void)
{
	uint32_t irq = lock();
	if (kick == TAKEN) {
		const int chip = model;
		restart();
		model = chip;
	}
	unlock(irq);
}
bool sid_bus_own(void)
{
	if (!sid_bus_take()) return false;
	const uint32_t t0 = time_us_32();
	sid_bus_raw(0x1F, 0xFF);                /* the own one starts the chip anew at this, ours at the word */
	sid_bus_raw(0x1F, 0xFB);
	for (uint32_t i = 0; time_us_32() - t0 < 100000; i++) {
		busy_wait_us(500);
		sid_bus_raw((uint8_t)(0x19 + i % 4), (uint8_t)SLINK_OWN[i % 4]);
	}
	busy_wait_us(50000);                    /* it is setting itself up, and doesn't hear what comes with give */
	sid_bus_give();
	return true;
}
#else
bool sid_bus_wired(void) { return false; }
bool sid_bus_take(void) { return false; }
void sid_bus_raw(uint8_t reg, uint8_t val) { (void)reg; (void)val; }
int sid_bus_heard(void) { return -1; }
void sid_bus_give(void) {}
bool sid_bus_own(void) { return false; }
#endif

bool sid_bus_missed(void)
{
	static uint32_t up;
	static uint16_t gaps;
	struct sback b;

	if (!sid_bus_back(&b)) return false;
	const bool missed = b.gaps != gaps && b.up_ms >= up && up;
	up = b.up_ms;
	gaps = b.gaps;
	return missed;
}

void sid_bus_fade(void)
{
	uint32_t irq = lock();
#ifdef SID_KICK
	if (kick != UP || in_dac) {   /* restarting, or a sample held: the flush knows those */
		unlock(irq);
		sid_bus_flush();
		return;
	}
#endif
	alarm_cancel();
	armed = false;
	q_head = q_tail;
	/* Each voice: release 1 (24 ms from full), then the gate off with its waveform kept, so the
	 * envelope runs down instead of the wave being cut. The volume stays: a step in $D418 is a
	 * click of its own (the 6581's DC offset, which the SIDKick emulates), and the next tune
	 * mostly sets the same. */
	for (uint8_t v = 0; v < 3; v++) {
		write_reg((uint8_t)(7 * v + 6), (uint8_t)((shadow[7 * v + 6] & 0xF0) | 0x01));
		write_reg((uint8_t)(7 * v + 4), (uint8_t)(shadow[7 * v + 4] & 0xFE));
	}
	unlock(irq);
}

bool sid_bus_8580(void) { return chip8580; }

void sid_bus_model(bool is8580)
{
	chip8580 = is8580;
#ifdef SID_KICK
	if (model == (int)is8580) return;
	uint32_t irq = lock();   /* the four together, before any queued write */
	model = is8580;
	if (kick == TAKEN) {
		/* sent after the restart that follows */
	} else if (kick != UP) {
		kick = RESTARTING;   /* sent when it is up, or once more if the other chip just was */
	} else {
		send_model();
		hold_us = time_us_64() + MODEL_HOLD_US;
		held = true;
	}
	unlock(irq);
#else
	(void)is8580;
#endif
}

int sid_bus_volume(void)
{
#ifdef SID_KICK
	return loud;
#else
	return SID_BUS_LOUDEST;
#endif
}

int sid_bus_gain(void)
{
#ifdef SID_BUS_WIRE
	if (snes && back.volume) return SID_BUS_LOUDEST;
#endif
	return sid_bus_volume();
}

void sid_bus_set_volume(int v)
{
#ifdef SID_KICK
	uint32_t irq = lock();
	loud = (uint8_t)(v < 0 ? 0 : v > SID_BUS_LOUDEST ? SID_BUS_LOUDEST : v);
	loud_told = true;
	if (alarm < 0) {}                           /* before sid_bus_init: a write would wait for ever */
	else if (kick == CHIP_SENT) kick = RESTARTING;   /* once more when it listens again */
	else if (kick == UP && !in_dac && !snes) {
		if (held && time_us_64() < hold_us) loud_due = true;   /* it still applies the last one, and hears nothing */
		else {
			send_model();
			hold_us = time_us_64() + MODEL_HOLD_US;
			held = true;
		}
	}   /* in the DAC mode: when it is the SID again; as the SNES our firmware has its own command, and then the same */
#ifdef SID_BUS_WIRE
	else if (kick == UP && snes) send_loud();
#endif
	unlock(irq);
#else
	(void)v;
#endif
}

#ifdef SID_KICK
void sid_bus_dac_led(bool on)
{
	uint32_t irq = lock();
	dac_dark = !on;
	if (kick == UP && in_dac) send_led(dac_dark);   /* else when it goes into the DAC mode */
	unlock(irq);
}
bool sid_bus_dac_lit(void) { return !dac_dark; }
void sid_bus_sid_led(bool on)
{
	uint32_t irq = lock();
	sid_dark = !on;
	if (held && time_us_64() >= hold_us) held = false;
	if (kick == UP && !in_dac && !held) send_led(sid_dark);   /* else when it is up, or before the next write */
	unlock(irq);
}
#else
void sid_bus_dac_led(bool on) { (void)on; }
bool sid_bus_dac_lit(void) { return true; }
void sid_bus_sid_led(bool on) { (void)on; }
#endif

void sid_bus_get_stats(struct sid_bus_stats *st, bool reset)
{
	uint32_t irq = lock();
	st->writes = stats.writes;
	st->dropped = stats.dropped;
	st->late_max = stats.late_max;
	st->queued_max = stats.queued_max;
	if (reset) {
		stats.writes = stats.dropped = stats.late_max = stats.queued_max = 0;
	}
	unlock(irq);
}

void sid_bus_init(void)
{
#ifdef SID_BUS_PARALLEL
	for (int i = 0; i < 8; i++) bus_mask |= 1u << PIN_D[i];
	for (int i = 0; i < 5; i++) bus_mask |= 1u << PIN_A[i];
	for (uint32_t v = 0; v < 256; v++)
		for (int i = 0; i < 8; i++) if (v & (1u << i)) d_bits[v] |= 1u << PIN_D[i];
	for (uint32_t a = 0; a < 32; a++)
		for (int i = 0; i < 5; i++) if (a & (1u << i)) a_bits[a] |= 1u << PIN_A[i];
	gpio_init_mask(bus_mask | 1u << PIN_CS);
	gpio_put_masked(bus_mask | 1u << PIN_CS, 1u << PIN_CS);
	gpio_set_dir_out_masked(bus_mask | 1u << PIN_CS);

	/* PHI2: 986842 Hz, half high (150 MHz / 152) */
	uint slice = pwm_gpio_to_slice_num(PIN_PHI2);
	gpio_set_function(PIN_PHI2, GPIO_FUNC_PWM);
	pwm_set_clkdiv_int_frac(slice, (uint8_t)(clock_get_hz(clk_sys) / 150000000u), 0);
	pwm_set_wrap(slice, PHI2_WRAP);
	pwm_set_gpio_level(PIN_PHI2, (PHI2_WRAP + 1) / 2);
	pwm_set_enabled(slice, true);
	busy_wait_us(20);
	for (uint8_t r = 0; r <= 0x18; r++) bus_write(r, 0);   /* silent, whatever it held */
#else
	/* The SIDKick's way back (../sidkick/README.md): a wire from its A8/IO. High before PHI2 runs: its own firmware takes
	 * a low there for a second SID's select. Never an output */
	gpio_init(PIN_BACK);
	gpio_pull_up(PIN_BACK);
#ifdef SID_BUS_WIRE
	uart_init(uart0, SBACK_BAUD);
	gpio_set_function(PIN_BACK, GPIO_FUNC_UART);
#endif
	gpio_init(PIN_CS);
	gpio_put(PIN_CS, 1);
	gpio_set_dir(PIN_CS, GPIO_OUT);
	gpio_init(PIN_OE);
	gpio_put(PIN_OE, 1);   /* the 595s' outputs off for now: the board's pull-downs hold the SID in reset */
	gpio_set_dir(PIN_OE, GPIO_OUT);
	gpio_init(PIN_RCLK);
	gpio_put(PIN_RCLK, 1);
	gpio_set_dir(PIN_RCLK, GPIO_OUT);
	spi_init(spi1, 10 * 1000 * 1000);
	spi_set_format(spi1, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
	gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
	gpio_set_function(PIN_SER, GPIO_FUNC_SPI);

#ifdef SID_KICK_SOCKET
	const uint16_t wrap = PHI2_WRAP;
	/* RES# high before PHI2 runs: the SIDKick never sees a reset */
	ctl = CTL_RES_N;
	shift_out(ctl);
	gpio_put(PIN_OE, 0);
#else
	const uint16_t wrap = 149;
#endif
	/* 1. PHI2: 1 MHz (the SIDKick: 986842 Hz), half high (150 MHz / 150) */
	uint slice = pwm_gpio_to_slice_num(PIN_PHI2);
	gpio_set_function(PIN_PHI2, GPIO_FUNC_PWM);
	pwm_set_clkdiv_int_frac(slice, (uint8_t)(clock_get_hz(clk_sys) / 150000000u), 0);
	pwm_set_wrap(slice, wrap);
	pwm_set_gpio_level(PIN_PHI2, (wrap + 1) / 2);
	pwm_set_enabled(slice, true);
#ifdef SID_KICK_SOCKET
	busy_wait_us(20);
	for (uint8_t r = 0; r <= 0x18; r++) bus_write(r, 0);   /* silent, whatever it held */
#else
	/* 2. RES# low, amplifier off, then let the 595s drive */
	ctl = 0;
	shift_out(ctl);
	gpio_put(PIN_OE, 0);
	/* 3. Out of reset after more than ten PHI2 cycles */
	busy_wait_us(20);
	ctl = CTL_RES_N;
	shift_out(ctl);
#endif
#ifndef SID_KICK
	/* 4. The amplifier 10 ms later, against the pop. With the SIDKick: after its restart */
	sleep_ms(10);
	if (!amp_off && !muted) ctl |= CTL_AMP_EN;
	shift_out(ctl);
#endif
#endif

	alarm = hardware_alarm_claim_unused(true);
	alarm_start();
#ifdef SID_KICK
	/* It has its own supply: it may still be in the DAC mode from before the clock's restart, or hang.
	 * If it is starting right now itself, it doesn't hear this */
	uint32_t irq = lock();
	restart();
	unlock(irq);
#endif
}

/* (locked) */
static void amplifier(void)
{
#ifndef SID_BUS_PARALLEL
	if (amp_off || muted) {
		ctl &= (uint16_t)~CTL_AMP_EN;
		if (alarm >= 0) shift_out(ctl);   /* at once (once sid_bus_init has run): no CS#, so the SID takes nothing */
	}
#ifdef SID_KICK
	else if (kick == UP) ctl |= CTL_AMP_EN;
#else
	else if (ctl & CTL_RES_N) ctl |= CTL_AMP_EN;   /* not before the start-up has set it */
#endif
#endif
}

void sid_bus_speaker(bool on)
{
#ifdef SID_BUS_PARALLEL
	(void)on;
#else
	uint32_t irq = lock();   /* the alarm also sends ctl */
	amp_off = !on;
	amplifier();
	unlock(irq);
#endif
}

void sid_bus_mute(bool on)
{
	uint32_t irq = lock();

	if (alarm < 0 || on == muted) {   /* before sid_bus_init: that starts silent */
		muted = on;
		unlock(irq);
		return;
	}
	if (on) {
		muted = true;
		amplifier();
#ifdef SID_KICK
		/* starting: it gets nothing when it is up. In its DAC mode the last sample stays: silence */
		if (kick == UP && !in_dac && !snes)   /* (the SNES' chip: its player silences it) */
#endif
			for (uint8_t r = 0; r <= 0x18; r++) bus_write(r, 0);
	} else {
		muted = false;
#ifdef SID_KICK
		/* It may have been started anew meanwhile: its chip or DAC mode again, then what it missed */
		if (kick == UP && does != SID_BUS_CHIP) amplifier();
		else if (kick == UP) {
			const bool dac = in_dac;
			uint8_t now[0x19];

			memcpy(now, shadow, sizeof now);
			alarm_cancel();
			q_head = q_tail;       /* (half a second old when it is up) */
			restart_same(now, dac, snes ? -1 : chip8580);   /* (a flush forgets `model`) */
		}
#else
		amplifier();
		write_all(shadow);
#endif
	}
	unlock(irq);
}
