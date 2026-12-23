/*
 * The SIDKick pico's loader: which of its two firmwares starts. It sits in the upper, empty half of the flash; the
 * original's start address is bent to it (tools/image.py), all else of the original stays as and where it was.
 *
 * After power on: the original, at once. After a restart (the clock's $FC, $F9 to $D41F makes the original start
 * anew, ../common/snes/slink.h ours): it looks at the SID's bus for LISTEN_US, and if the clock says SNES there, ours.
 * It can take its time: the SID board's 595s keep a write's address and data on the lines until the next.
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

#include "slink.h"                  /* slink_word */

#define LISTEN_US 60000             /* the clock says it from the restart on, for longer than that takes */
#define ADR0 16                     /* the SIDKick's pins: D0-D7 on 0-7, A0-A4 on 16-20, the lines' driver on at 8 = low */
#define DRIVER 8
#define PINS (0xFFu | 1u << DRIVER | 0x1Fu << ADR0)

#define REG(a) (*(volatile uint32_t *)(a))
#define PAD(p) REG(PADS_BANK0_BASE + PADS_BANK0_GPIO0_OFFSET + 4u * (p))
#define FUNC(p) REG(IO_BANK0_BASE + IO_BANK0_GPIO0_CTRL_OFFSET + 8u * (p))
#define USED (RESETS_RESET_IO_BANK0_BITS | RESETS_RESET_PADS_BANK0_BITS | RESETS_RESET_TIMER0_BITS)

/* tools/image.py writes both: where the original starts, where our firmware's vectors are */
struct where { char is[8]; uint32_t original, ours; };
const volatile struct where __attribute__((section(".where"), used)) where = { { 'S', 'K', 'L', 'O', 'A', 'D', 'E', 'R' }, 0, 0 };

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

static bool said_snes(void)
{
	const uint32_t held = REG(RESETS_BASE + RESETS_RESET_OFFSET) & USED;
	const uint32_t ref = REG(CLOCKS_BASE + CLOCKS_CLK_REF_CTRL_OFFSET);
	uint32_t pad[21], func[21], state = 0;
	bool said = false;

	REG(RESETS_BASE + REG_ALIAS_CLR_BITS + RESETS_RESET_OFFSET) = USED;
	while (~REG(RESETS_BASE + RESETS_RESET_DONE_OFFSET) & USED) {}
	crystal();
	reference(CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC);
	REG(TICKS_BASE + TICKS_TIMER0_CYCLES_OFFSET) = 12;
	REG(TICKS_BASE + TICKS_TIMER0_CTRL_OFFSET) = TICKS_TIMER0_CTRL_ENABLE_BITS;
	for (uint32_t p = 0; p < 21; p++) if (PINS >> p & 1) {
		pad[p] = PAD(p);
		func[p] = FUNC(p);
		FUNC(p) = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;
		PAD(p) = PADS_BANK0_GPIO0_IE_BITS | PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
	}
	REG(SIO_BASE + SIO_GPIO_OUT_CLR_OFFSET) = 1u << DRIVER;
	REG(SIO_BASE + SIO_GPIO_OE_SET_OFFSET) = 1u << DRIVER;

	const uint32_t from = REG(TIMER0_BASE + TIMER_TIMERAWL_OFFSET);
	uint32_t was = 0;
	while (!said && REG(TIMER0_BASE + TIMER_TIMERAWL_OFFSET) - from < LISTEN_US) {
		const uint32_t in = REG(SIO_BASE + SIO_GPIO_IN_OFFSET) & PINS;
		if (in == was) said = slink_word(&state, in >> ADR0, in & 0xFF);       /* twice the same: not in the middle of a change */
		was = in;
	}

	REG(SIO_BASE + SIO_GPIO_OE_CLR_OFFSET) = 1u << DRIVER;
	for (uint32_t p = 0; p < 21; p++) if (PINS >> p & 1) { PAD(p) = pad[p]; FUNC(p) = func[p]; }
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

void __attribute__((noreturn, section(".entry"))) loader(void)
{
	const uint32_t ours = where.ours;
	const volatile uint32_t *const vectors = (const volatile uint32_t *)ours;

	if (REG(WATCHDOG_BASE + WATCHDOG_REASON_OFFSET)
		&& vectors[0] - SRAM_BASE <= SRAM_END - SRAM_BASE && vectors[1] - ours < 0x100000 && vectors[1] & 1    /* there is one */
		&& said_snes()) {
		REG(PPB_BASE + 0xED08) = ours;      /* VTOR */
		go(vectors[0], vectors[1]);
	}
	go(*(const volatile uint32_t *)XIP_BASE, where.original);
}
