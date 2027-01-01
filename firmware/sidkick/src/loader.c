/*
 * The SIDKick pico's loader: which of its firmwares starts. It sits in the upper, empty half of the flash; the
 * original's start address is bent to it (tools/image.py), all else of the original stays as and where it was.
 *
 * After power on: ours, at once, which is the SID until the clock wants the SNES. Without ours, or if it hung (its
 * watchdog's timer ran out): the original. After a restart (the clock's $FF, $FB to $D41F makes the original start
 * the chip anew, $FC, $F9 ours, ../common/snes/slink.h): it looks at the SID's bus for LISTEN_US, and if the clock says SNES there, ours,
 * if it says UPDT, the updater (updater.c), if OWNS, the original.
 * It can take its time: the SID board's 595s keep a write's address and data on the lines until the next.
 * A firmware is started only if its note says that it is whole (../common/snes/sload.h); without the original's: the updater.
 * What it needs of the chip it puts back as the boot ROM left it. No SDK, no RAM but the stack.
 */
#include <stdbool.h>
#include <stdint.h>

#include "hardware/regs/addressmap.h"
#include "hardware/regs/clocks.h"
#include "hardware/regs/io_bank0.h"
#include "hardware/regs/pads_bank0.h"
#include "hardware/regs/resets.h"
#include "hardware/regs/sio.h"
#include "hardware/regs/ticks.h"
#include "hardware/regs/timer.h"
#include "hardware/regs/watchdog.h"
#include "hardware/regs/xosc.h"

#include "sload.h"
#include "slink.h"                  /* slink_said */

#define LISTEN_US 60000             /* the clock says it from the restart on, for longer than that takes */
#define ADR0 14                     /* the SIDKick's pins: D0-D7 on 0-7, A0-A4 on 14-18 (pins.h). Never an output */
#define PINS (0xFFu | 0x1Fu << ADR0)
#define END (ADR0 + 5u)

#define REG(a) (*(volatile uint32_t *)(a))
#define PAD(p) REG(PADS_BANK0_BASE + PADS_BANK0_GPIO0_OFFSET + 4u * (p))
#define FUNC(p) REG(IO_BANK0_BASE + IO_BANK0_GPIO0_CTRL_OFFSET + 8u * (p))
#define USED (RESETS_RESET_IO_BANK0_BITS | RESETS_RESET_PADS_BANK0_BITS | RESETS_RESET_TIMER0_BITS)

/* Its name and version; it starts right behind them (SLOAD_ENTRY). Version 1 had the original's start address here, 2 started the original when nothing was said */
struct name { char is[8]; uint32_t version, none; };
const struct name __attribute__((section(".where"), used)) name = { { 'S', 'K', 'L', 'O', 'A', 'D', 'E', 'R' }, 3, 0 };
#define NOTE(part) ((const volatile struct sload_note *)(SLOAD_XIP + SLOAD_AT_NOTES + (part) * SLOAD_SECTOR))

enum heard { NOTHING, SNES, UPDATER, OWN };

static void crystal(void)
{
	if (REG(XOSC_BASE + XOSC_STATUS_OFFSET) & XOSC_STATUS_STABLE_BITS) return;
	REG(XOSC_BASE + XOSC_CTRL_OFFSET) = XOSC_CTRL_FREQ_RANGE_VALUE_1_15MHZ;
	REG(XOSC_BASE + XOSC_STARTUP_OFFSET) = 6 * 47;          /* 6 ms */
	REG(XOSC_BASE + REG_ALIAS_SET_BITS + XOSC_CTRL_OFFSET) = XOSC_CTRL_ENABLE_VALUE_ENABLE << XOSC_CTRL_ENABLE_LSB;
	while (!(REG(XOSC_BASE + XOSC_STATUS_OFFSET) & XOSC_STATUS_STABLE_BITS)) {}
}
static void reference(uint32_t source)
{
	REG(CLOCKS_BASE + CLOCKS_CLK_REF_CTRL_OFFSET) = source;
	while (!(REG(CLOCKS_BASE + CLOCKS_CLK_REF_SELECTED_OFFSET) >> (source & CLOCKS_CLK_REF_CTRL_SRC_BITS) & 1)) {}
}

static enum heard listen(void)
{
	const uint32_t held = REG(RESETS_BASE + RESETS_RESET_OFFSET) & USED;
	const uint32_t ref = REG(CLOCKS_BASE + CLOCKS_CLK_REF_CTRL_OFFSET);
	uint32_t pad[END], func[END], snes = 0, updater = 0, own = 0;
	enum heard said = NOTHING;

	REG(RESETS_BASE + REG_ALIAS_CLR_BITS + RESETS_RESET_OFFSET) = USED;
	while (~REG(RESETS_BASE + RESETS_RESET_DONE_OFFSET) & USED) {}
	crystal();
	reference(CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC);
	REG(TICKS_BASE + TICKS_TIMER0_CYCLES_OFFSET) = 12;
	REG(TICKS_BASE + TICKS_TIMER0_CTRL_OFFSET) = TICKS_TIMER0_CTRL_ENABLE_BITS;
	for (uint32_t p = 0; p < END; p++) if (PINS >> p & 1) {
		pad[p] = PAD(p);
		func[p] = FUNC(p);
		FUNC(p) = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;
		PAD(p) = PADS_BANK0_GPIO0_IE_BITS | PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
	}

	const uint32_t from = REG(TIMER0_BASE + TIMER_TIMERAWL_OFFSET);
	uint32_t was = 0;
	while (!said && REG(TIMER0_BASE + TIMER_TIMERAWL_OFFSET) - from < LISTEN_US) {
		const uint32_t in = REG(SIO_BASE + SIO_GPIO_IN_OFFSET) & PINS;
		if (in == was) {                        /* twice the same: not in the middle of a change */
			if (slink_word(&snes, in >> ADR0, in & 0xFF)) said = SNES;
			if (slink_said(SLINK_UPDATER, &updater, in >> ADR0, in & 0xFF)) said = UPDATER;
			if (slink_said(SLINK_OWN, &own, in >> ADR0, in & 0xFF)) said = OWN;
		}
		was = in;
	}

	for (uint32_t p = 0; p < END; p++) if (PINS >> p & 1) { PAD(p) = pad[p]; FUNC(p) = func[p]; }
	REG(TICKS_BASE + TICKS_TIMER0_CTRL_OFFSET) = 0;
	reference(ref);
	REG(RESETS_BASE + REG_ALIAS_SET_BITS + RESETS_RESET_OFFSET) = held;
	return said;
}

static void __attribute__((noreturn)) go(uint32_t stack, uint32_t start)
{
	__asm volatile("msr msplim, %2\n msr msp, %0\n bx %1" : : "r"(stack), "r"(start), "r"(0));
	__builtin_unreachable();
}

static void __attribute__((noreturn)) go_to(uint32_t at)
{
	const volatile uint32_t *const vectors = (const volatile uint32_t *)(SLOAD_XIP + at);

	REG(PPB_BASE + 0xED08) = SLOAD_XIP + at;        /* VTOR */
	go(vectors[0], vectors[1]);
}

void __attribute__((noreturn, section(".entry"))) loader(void)
{
	const uint32_t reason = REG(WATCHDOG_BASE + WATCHDOG_REASON_OFFSET);
	enum heard said = reason ? listen() : NOTHING;

	if (said == NOTHING) said = reason & WATCHDOG_REASON_TIMER_BITS ? OWN : SNES;
	if (said == SNES && sload_whole(NOTE(SLOAD_SNES))) go_to(SLOAD_AT_SNES);
	if (said == UPDATER || !sload_whole(NOTE(SLOAD_SID))) go_to(SLOAD_AT_UPDATER);
	go(*(const volatile uint32_t *)XIP_BASE, NOTE(SLOAD_SID)->start);
}
