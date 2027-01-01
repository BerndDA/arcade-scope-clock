/*
 * F-Zero on the clock's Pico 2 W, as Super Mario Kart (../../kart, main.c there): the game in our console
 * (../../common/snes) and its strokes on core 0, the beam on core 1, the gamepad over Bluetooth, the game's own sound by
 * the SIDKick. The beam, the pad, the SID's bus and the clock's settings are the clock's own code
 * (../../controller/src). Over USB: README.md has the keys.
 */
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "boot.h"
#include "calib.h"
#include "pad.h"
#include "settings.h"
#include "sid_bus.h"

#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "console.h"
#include "game.h"
#include "picture.h"
#include "saves.h"
#include "scene.h"
#include "sound.h"
#include "sum.h"
#include "tracks.h"
#include "usbview.h"

extern const uint8_t fz_rom[], fz_ipl[];
static uint8_t __attribute__((aligned(4))) ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4];
static struct console con;
static uint32_t frame;                  /* since the console was switched on */
static bool run;                        /* the tests' keys (game.h) instead of the pad's */
static int track = -1;                  /* on the way to this course's race: the tests' keys through the menus, not waiting */
static bool shown;                      /* a course reached that way: nothing of it is kept */
static bool leaving;                    /* back to the clock */
static uint16_t press; static int pressed;   /* a key from USB, for so many frames */

enum { B = 0x8000, Y = 0x4000, SELECT = 0x2000, START = 0x1000, UP = 0x0800, DOWN = 0x0400, LEFT = 0x0200, RIGHT = 0x0100, A = 0x0080, X = 0x0040, L = 0x0020, R = 0x0010 };

/* As simulator/tools/f-zero/fz_play.c */
static uint16_t buttons(void)
{
	static const uint16_t drive[6] = { B, R, SELECT, START, A, Y }, menu[6] = { B, X, SELECT, START, 0, 0 };
	static const uint8_t from[6] = { PAD_A, PAD_B, PAD_SELECT, PAD_START, PAD_MENU, PAD_VOLUME };
	const struct pad_state p = pad_get();
	const bool race = scene_race(&con);
	unsigned b = (p.left ? LEFT : 0) | (p.right ? RIGHT : 0) | (p.up ? UP : 0) | (p.down ? DOWN : 0);

	if (race && b & UP) b |= A;             /* the boost */
	if (race && b & DOWN) b |= Y;           /* the brake */
	for (int i = 0; i < 6; i++) if (p.buttons & from[i]) b |= (race ? drive : menu)[i];
	if (b & R && b & LEFT) b ^= R | L;      /* one button to lean: to the side one steers */
	return (uint16_t)b;
}

#define THERE 1420                      /* game.h's keys are in a race that begins */

/* To the SID's bus, which sends each write at its time. The sound begins LEAD after its frame: the game may take
   that long to work it out, and the picture isn't there earlier, either. The bus' mute doesn't know these writes */
#define LEAD 20000
#define QUIET_US 700000                 /* the SIDKick starts anew, sid_bus_init */
static void to_sid(uint32_t us, uint8_t reg, uint8_t val) { sid_bus_queue(us, SID_BUS_CMD | reg, val); }
static uint32_t chip_from;              /* when it was sent for */
static bool sounds(void) { return !settings.sound_off && (chip_from == 0 || time_us_32() - chip_from > QUIET_US) && !(chip_from = 0); }

static void power_on(void)
{
	memset(ram, 0, sizeof ram); memset(vram, 0, sizeof vram); memset(aram, 0, sizeof aram);
	con.rom = fz_rom; con.ram = ram; con.vram = vram; con.aram = aram;
	con_reset(&con, fz_ipl);
	if (!run && track < 0) saves_load(con.sram);    /* the tests' run and the way to a course begin with none, as on the Mac */
	else memset(con.sram, 0, sizeof con.sram);
	sound_start(&con, to_sid);
	shown = false;
	frame = 0;
}

/* A crash: where, into the watchdog's registers, and start again (as ../../doom); so does a game that hangs for 8 s.
   arm-none-eabi-addr2line -e build/scope_fzero.elf tells the line */
#define FAULT 0xFA0173EDu
void __attribute__((used)) fault_note(const uint32_t *f)
{
	watchdog_hw->scratch[0] = FAULT;
	watchdog_hw->scratch[1] = f[6];
	watchdog_hw->scratch[2] = f[5];
	boot_note(BOOT_GAME);          /* else the clock starts */
	watchdog_reboot(0, 0, 0);
	for (;;) tight_loop_contents();
}
void __attribute__((naked)) isr_hardfault(void)
{
	__asm volatile("mov r1, lr\n movs r0, #4\n tst r0, r1\n ite eq\n mrseq r0, msp\n mrsne r0, psp\n b fault_note\n");
}
static uint32_t fault[2];

static uint32_t stack[STACK_KB * 256];  /* our own: the SDK's is too small. Filled, to see how much is used */
#define UNUSED 0x5ac0ffeeu

/* Times: the game's, the picture's, both together; [1]: in a race */
static struct { uint32_t n, game, picture, most_game, most_picture, most; } work[2];
static uint32_t left_out;

static void stats(void)
{
	struct beam_stats b;
	int strokes, orbits, darker;
	uint32_t sent, skipped, cut;
	size_t i = 0;

	while (stack[i] == UNUSED) i++;
	if (fault[0]) printf("started again after a crash: pc %08x, lr %08x\n", (unsigned)fault[0], (unsigned)fault[1]);
	for (int r = 0; r < 2; r++) {
		const float n = work[r].n ? 1000.0f * (float)work[r].n : 1.0f;
		printf("%s: %u frames, game %.1f ms (most %.1f), picture %.1f (most %.1f), both at most %.1f\n", r ? "race" : "menus", (unsigned)work[r].n,
			(double)((float)work[r].game / n), (double)((float)work[r].most_game / 1000.0f), (double)((float)work[r].picture / n), (double)((float)work[r].most_picture / 1000.0f), (double)((float)work[r].most / 1000.0f));
	}
	beam_get_stats(&b, 1);
	picture_stats(&strokes, &orbits, &darker);
	usbview_stats(&sent, &skipped, &cut);
	printf("frame %u, screen %02x %02x, course %d | pictures left out %u, made darker %d | strokes %d, orbits %d | refill %u us, late %u | stack %u of %u | pad %s\n",
		(unsigned)frame, ram[0x54], ram[0x55], ram[0x53], (unsigned)left_out, darker, strokes, orbits, (unsigned)b.fill_us, (unsigned)b.late, (unsigned)(sizeof stack - 4 * i), (unsigned)sizeof stack, pad_get().connected ? "there" : "not there");
	struct sid_bus_stats bus;
	sid_bus_get_stats(&bus, true);
	printf("sound: writes %u, late at most %u us, dropped %u, queued at most %u\n", (unsigned)bus.writes, (unsigned)bus.late_max, (unsigned)bus.dropped, (unsigned)bus.queued_max);
	struct sback back;
	if (sid_bus_back(&back)) printf("the SIDKick: up for %u s, core 1 busy %u %%, gaps %u, lost %u, late %u\n", (unsigned)(back.up_ms / 1000), back.busy, back.gaps, back.lost, back.late);
	else printf("the SIDKick says nothing\n");
	printf("viewer: frames sent %u, skipped %u, hurried %u, SID writes lost %u\n", (unsigned)sent, (unsigned)skipped, (unsigned)cut, (unsigned)usbview_sid_lost());
	saves_stats();
	memset(work, 0, sizeof work);
	left_out = 0;
}

static void console(void)
{
	static char before;
	static const char KEYS[] = "BYsSudlrAXLR";
	const int c = getchar_timeout_us(0);

	if (c == PICO_ERROR_TIMEOUT) return;
	if (usbview_key(c)) {
		if (c == 0x02) sound_again();
		return;
	}
	usbview_idle(0);                /* no line inside a packet */
	if (before) {
		const char *k = c ? strchr(KEYS, c) : NULL;
		if (before == 'k' && k) { press = (uint16_t)(0x8000 >> (k - KEYS)); pressed = 8; }
		if (before == 't' && c >= 'A' && c < 'A' + FZ_COURSES) { run = false; track = c - 'A'; power_on(); }
		before = 0;
		return;
	}
	if (c == 'k' || c == 't') before = (char)c;
	if (c == 'T' || c == 'W') picture_wide = c == 'W';      /* the tube's picture, a scope's: until the next start */
	if (c == 's') stats();
	if (c == 'p') picture_print();
	if (c == 'c') leaving = true;
	if (c == 'n') { run = false; track = -1; power_on(); }
	if (c == 'm') { run = true; track = -1; power_on(); }               /* the tests' run, 3000 frames */
}

/* Back to the clock: START, SELECT or MENU held for a second and a half, or c over USB; what the game keeps is written first */
#define HOLD 90
static void leave(void)
{
	static int held;
	held = pad_get().buttons & (PAD_START | PAD_SELECT | PAD_MENU) ? held + 1 : 0;
	if (held >= HOLD) leaving = true;
	if (!leaving || (!run && track < 0 && !shown && !saves_done())) return;
	sid_bus_mute(true);
	pad_sleep(true);                /* else the pad holds on to this connection for its 4 s and takes no new one */
	sleep_ms(150);
	boot_into(BOOT_CLOCK);
}

static void play(void)
{
	const uint32_t tick = 16639;    /* 60.0988 a second */
	uint32_t next = time_us_32();

	watchdog_enable(8000, true);
	for (;;) {
		watchdog_update();
		console();
		pad_poll();
		uint16_t pad = buttons();
		if (pressed) { pressed--; pad |= press; }
		if (run || track >= 0) pad = keys((int)frame + 1);
		if (track >= 0 && frame >= 1023 && frame < 1110) ram[0x53] = (uint8_t)track;   /* as scenes.js: while the race is loaded */
		const uint32_t a = time_us_32();
		sound_frame(&con, next + LEAD, !run && track < 0 && sounds());
		con_frame(&con, pad);
		sound_end(&con);
		if (usbview_snes_again()) sound_again();
		if (sid_bus_missed()) sound_again();
		frame++;
		if (frame == THERE && track >= 0) { track = -1; shown = true; }
		if (!run && track < 0 && !shown) saves_frame(con.sram);
		leave();
		const uint32_t b = time_us_32();
		const bool late = (int32_t)(b - next) >= (int32_t)tick || (track >= 0 && frame % 4);     /* the picture left out, to catch up */
		if (!late) picture_frame(&con);
		else left_out++;
		const uint32_t e = time_us_32();
		const int r = scene_race(&con);
		work[r].n++;
		work[r].game += b - a; work[r].picture += e - b;
		if (b - a > work[r].most_game) work[r].most_game = b - a;
		if (e - b > work[r].most_picture) work[r].most_picture = e - b;
		if (e - a > work[r].most) work[r].most = e - a;
		if (run && frame % 500 == 0) {
			usbview_idle(0);
			printf("%u %08x\n", (unsigned)frame, (unsigned)sum(&con));
			if (frame % 1000 == 0) stats();
			if (frame == 3000) { printf("end\n"); run = false; power_on(); }
		}
		if (run || track >= 0) { next = time_us_32(); continue; }     /* these don't wait */
		next += tick;
		const int32_t wait = (int32_t)(next - time_us_32());
		if (wait > 0) usbview_idle((uint32_t)wait);
		else {
			usbview_idle(300);              /* its buffer full again: else the page gets nothing while a song loads */
			if (wait < -100000) next = time_us_32();
		}
	}
}

static void card(void)
{
	pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "SCOPE CLOCK");
	pad_card_line('T', "F-ZERO");
	pad_card_line('L', "A\tdrive, OK");
	pad_card_line('L', "B\tlean, back");
	pad_card_line('L', "up\tboost");
	pad_card_line('L', "down\tbrake");
	pad_card_line('L', "MENU\tboost");
	pad_card_line('L', "VOLUME\tbrake");
	pad_card_line('L', "START\tpause, held: the clock");
	pad_card_send();
}

int main(void)
{
	static struct stream_cfg cfg;

	if (watchdog_hw->scratch[0] == FAULT) { fault[0] = watchdog_hw->scratch[1]; fault[1] = watchdog_hw->scratch[2]; }
	watchdog_hw->scratch[0] = 0;
	stdio_init_all();
	const bool stored = settings_load();    /* the clock's: only read */
	calib_cfg(&cfg);
	picture_wide = !settings.round;         /* the menu's SCREEN: TUBE or SCOPE */
	beam_start(&cfg);
	picture_text("F-ZERO", "LOADING");
	sid_bus_mute(settings.sound_off);
	sid_bus_speaker(!settings.speaker_off);
	sid_bus_init();                         /* the SIDKick starts anew, half a second */
	sid_bus_set_volume(boot_volume(SID_BUS_LOUDEST));
	usbview_sid_chip(settings.sid_auto || settings.sid8580);
	if (cyw43_arch_init()) printf("no radio\n");
	else { pad_init(); card(); }
	printf("fzero: %u MHz, settings %s\n", (unsigned)(clock_get_hz(clk_sys) / 1000000), stored ? "from the flash" : "default");
	/* Switched on together with the clock, the SIDKick wasn't listening yet: once more, unless it answers */
	if (!watchdog_caused_reboot()) {
		while (time_us_32() < 1200000 && !sid_bus_back(NULL)) tight_loop_contents();
		if (!sid_bus_back(NULL)) sid_bus_restart();
	}
	chip_from = time_us_32() | 1;
	saves_begin();
	power_on();
	for (size_t i = 0; i < sizeof stack / sizeof stack[0]; i++) stack[i] = UNUSED;
	__asm volatile("msr msplim, %1\n msr msp, %0\n bx %2" : : "r"(stack + sizeof stack / sizeof stack[0]), "r"(stack), "r"(play));
	__builtin_unreachable();
}
