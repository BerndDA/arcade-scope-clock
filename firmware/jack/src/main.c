/*
 * Jack in the Dark on the clock's Pico 2 W: the engine and its strokes on core 0, the beam on core 1, the gamepad over
 * Bluetooth, its sounds by the SIDKick's DAC mode. The beam, the pad, the SID's bus and the clock's settings are the
 * clock's own code (../controller/src), the way of it all is Doom's (../doom) and Wolfenstein's (../wolfenstein). Over USB: README.md has the keys.
 * GPL-2.0-or-later, as FITD.
 */
#include <malloc.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "calib.h"
#include "pad.h"
#include "saves.h"
#include "settings.h"
#include "sid_bus.h"

#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "hardware/watchdog.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "boot.h"

#include "jackdemo.h"
#include "lean_game.h"
#include "picture.h"
#include "doomlines.h"
#include "usbview.h"

extern const uint8_t jack_data[];               /* data.S */

/* ------------------------------------------------------------------ sound */

#define LEAD_US 15000           /* mixed ahead */

/* Every 5 ms, by an interrupt of its own below all others, so a sound goes on while a frame takes its time:
   what is due in the next LEAD_US, to the queue of the SID's bus */
static uint32_t mix_most, mix_sum, mix_since;
static void sound_mix(void)
{
    static uint32_t due, part;                  /* the next sample's time, and 1/LEAN_SOUND_HZ us of it */
    static bool on;
    const uint32_t a = time_us_32();
    uint8_t s[32];

    if (!on) due = time_us_32() + 1000;         /* silence: nothing is sent, the DAC keeps its middle */
    if ((int32_t)(due - time_us_32()) < 0) due = time_us_32();
    while ((int32_t)(due - time_us_32()) < LEAD_US) {
        on = lean_sound(s, sizeof s);
        if (!on) break;
        for (size_t i = 0; i < sizeof s; i++) {
            sid_bus_queue(due, 0x18, s[i]);
            part += 1000000;
            due += part / LEAN_SOUND_HZ;
            part %= LEAN_SOUND_HZ;
        }
    }
    const uint32_t us = time_us_32() - a;
    if (us > mix_most) mix_most = us;
    mix_sum += us;
}
static uint mix_irq;
static bool sound_tick(repeating_timer_t *t) { (void)t; irq_set_pending(mix_irq); return true; }

static void sound_start(void)
{
    sid_bus_mute(settings.sound_off);
    sid_bus_speaker(!settings.speaker_off);
    sid_bus_init();
    sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);      /* the DAC mode: $D418 is the sample */
    sid_bus_queue(time_us_32(), 0x18, 128);
}
static void sound_run(void)                     /* once the engine is there */
{
    static repeating_timer_t timer;

    mix_irq = (uint)user_irq_claim_unused(true);
    irq_set_exclusive_handler(mix_irq, sound_mix);
    irq_set_priority(mix_irq, PICO_LOWEST_IRQ_PRIORITY);
    irq_set_enabled(mix_irq, true);
    mix_since = time_us_32();
    add_repeating_timer_ms(-5, sound_tick, NULL, &timer);
}

/* ------------------------------------------------- what the engine wants */

/* A crash: where, into the watchdog's registers, and start again (as ../controller/src/system/main.c); so does a game
   that hangs for 8 s. arm-none-eabi-addr2line -e build/scope_jack.elf tells the line */
#define FAULT 0xFA0173EDu
void __attribute__((used)) fault_note(const uint32_t *frame)
{
    watchdog_hw->scratch[0] = FAULT;
    watchdog_hw->scratch[1] = frame[6];
    watchdog_hw->scratch[2] = frame[5];
    watchdog_reboot(0, 0, 0);
    for (;;) tight_loop_contents();
}
void __attribute__((naked)) isr_hardfault(void)
{
    __asm volatile("mov r1, lr\n movs r0, #4\n tst r0, r1\n ite eq\n mrseq r0, msp\n mrsne r0, psp\n b fault_note\n");
}
static uint32_t fault[2];

static uint32_t stack[STACK_KB * 256];          /* our own: the SDK's is too small. Filled, to see how much is used */
#define UNUSED 0x5ac0ffeeu

static struct { uint32_t frames, draw, draw_most, us, most, flown, fly, fly_most; int strokes, orbits; } work;

static void stats(void)
{
    struct beam_stats b;
    struct sid_bus_stats s;
    size_t i = 0;
    const float n = work.frames ? (float)work.frames : 1.0f;
    const int *m = lean_most();
    const struct mallinfo heap = mallinfo();
    uint32_t sent, skipped, cut;

    while (stack[i] == UNUSED) i++;
    if (fault[0]) printf("started again after a crash: pc %08x, lr %08x\n", (unsigned)fault[0], (unsigned)fault[1]);
    beam_get_stats(&b, 1);
    sid_bus_get_stats(&s, true);
    printf("%s; frames %u: %.1f ms each, most %.1f, of it strokes %.1f, most %.1f\n", lean_where(), (unsigned)work.frames, (double)((float)work.us / n / 1000.0f),
           (double)((float)work.most / 1000.0f), (double)((float)work.draw / n / 1000.0f), (double)((float)work.draw_most / 1000.0f));
    if (work.flown) printf("flights: %u frames, %.1f ms each, most %.1f\n", (unsigned)work.flown, (double)((float)work.fly / (float)work.flown / 1000.0f), (double)((float)work.fly_most / 1000.0f));
    printf("most: strokes %d, orbits %d, frames made darker %d; faces %d, points %d, bodies %d, left out %d | heap %u\n", work.strokes, work.orbits, picture_crowded(), m[0], m[1], m[2], m[3], (unsigned)heap.uordblks);
    printf("refill %u us, late %u | sound late %u us, dropped %u | stack %u of %u | pad %s\n", (unsigned)b.fill_us, (unsigned)b.late, (unsigned)s.late_max, (unsigned)s.dropped,
           (unsigned)(sizeof stack - 4 * i), (unsigned)sizeof stack, pad_get().connected ? "there" : "not there");
    printf("sound: %.1f %% of the time, most %u us at once, queued at most %u\n", (double)(100.0f * (float)mix_sum / (float)(time_us_32() - mix_since)), (unsigned)mix_most, (unsigned)s.queued_max);
    mix_most = mix_sum = 0;
    mix_since = time_us_32();
    usbview_stats(&sent, &skipped, &cut);
    printf("viewer: frames sent %u, skipped %u, hurried %u\n", (unsigned)sent, (unsigned)skipped, (unsigned)cut);
    memset(&work, 0, sizeof work);
}

static uint8_t kept[SAVE_BYTES];                /* from one time to the next: the menu's choices */

/* The pad: the cross walks and turns, A looks, takes, fights (the game's space bar), B runs and is no in the menus,
   START the inventory, MENU the game's menu, VOLUME the sound. Over USB the same: k and a letter, for a tenth of a second */
static void keys(void)
{
    static uint32_t usb_since;
    static int usb;
    static char before;
    static bool volume, mute;
    const struct pad_state p = pad_get();
    int c;

    if (usb && time_us_32() - usb_since > 100000) usb = 0;
    if (!usb && (c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT && !usbview_key(c)) {
        if (before == 'k') { usb = c; usb_since = time_us_32(); before = 0; }
        else {
            before = (char)c;
            usbview_idle(0);                    /* no line inside a packet */
            if (c == 'R' || c == 'W') doomlines_wide = c == 'W';        /* the round picture, a scope's: until the next start */
            if (c == 'f' || c == 'F') lean_follow(c == 'F');            /* the camera: the game's own, behind */
            if (c == 's') stats();
            if (c == 'p') picture_print();
            if (c == 'c') lean_quit();
            if (c == 'D') lean_demo();
        }
    }
    const bool b = p.buttons & PAD_B || usb == 'B', v = p.buttons & PAD_VOLUME;
    lean_running = b;
    lean_keys((p.up || usb == 'U') | (p.down || usb == 'D') << 1 | (p.left || usb == 'L') << 2 | (p.right || usb == 'R') << 3, p.buttons & PAD_A || usb == 'A',
              p.buttons & PAD_MENU || usb == 'E' ? 0x1b : p.buttons & PAD_START || usb == 'N' ? 0x1c : b ? 1 : 0);
    if (v && !volume) sid_bus_mute(mute = !mute);
    volume = v;
}

/* The demo starts as the game does, from nothing: a note over the restart. A button ends it, the same way */
#define DEMO 0x4a444d4fu
void lean_demo(void)
{
    for (int i = 0; i < 200 && !saves_done(); i++) saves_frame(kept);
    watchdog_hw->scratch[0] = DEMO;
    boot_into(BOOT_GAME);
}
static void demo_keys(void)
{
    const struct pad_state p = pad_get();
    static bool rest;                           /* the one that chose DEMO is up again */
    const bool any = p.up || p.down || p.left || p.right || p.buttons & (PAD_A | PAD_B | PAD_START | PAD_MENU);

    if (!any) rest = true;
    else if (rest) boot_into(BOOT_GAME);
}

#define VIEW_US 15000           /* as long a frame waits for its picture to go out to the viewer */
#define TICKS_MOST 12           /* a frame that took longer: the game goes slower, nobody walks through a wall */
unsigned lean_frame(void)
{
    static uint64_t last_tick;
    static uint32_t last;
    const uint32_t a = time_us_32();
    const int n = picture_frame();
    const uint32_t b = time_us_32(), draw = b - a, us = b - last;
    uint64_t now;

    if (lean_flight()) { work.flown++; work.fly += us; if (us > work.fly_most) work.fly_most = us; }
    else if (work.frames++) { work.us += us; if (us > work.most) work.most = us; }
    lean_options_keep(kept);
    saves_frame(kept);
    work.draw += draw;
    if (draw > work.draw_most) work.draw_most = draw;
    if (n > work.strokes) work.strokes = n;
    if (picture_orbits() > work.orbits) work.orbits = picture_orbits();
    do {
        watchdog_update();
        pad_poll();
        keys();
        if (usbview_busy()) usbview_idle(500);  /* (the viewer's page is on: the picture to it takes some 10 ms) */
        if (lean_demo_on()) demo_keys();
        now = time_us_64() * 60 / 1000000;
    } while ((usbview_busy() && time_us_32() - b < VIEW_US) || now < last_tick + (lean_demo_on() && !lean_flight() ? JACKDEMO_TICKS : 1));
    const uint64_t ticks = now - last_tick;
    last_tick = now;
    last = time_us_32();
    return ticks > TICKS_MOST ? TICKS_MOST : (unsigned)ticks;
}

/* QUIT: back to the clock, which lies beside us in the flash */
void lean_quit(void)
{
    for (int i = 0; i < 200 && !saves_done(); i++) saves_frame(kept);
    sid_bus_mute(true);
    pad_sleep(true);                            /* else the pad holds on to this connection for its 4 s and takes no new one */
    sleep_ms(150);
    boot_into(BOOT_CLOCK);
    for (;;) tight_loop_contents();
}
void lean_stop(const char *why)
{
    picture_text("STOPPED", why);
    for (uint32_t i = 0;; i++) {
        watchdog_update();
        pad_poll();
        if (getchar_timeout_us(0) == 'c' || pad_get().buttons & PAD_MENU) lean_quit();
        if (i % 20 == 0) printf("stopped: %s\n", why);
        sleep_ms(100);
    }
}

/* ------------------------------------------------------------------ start */

static bool demo;
static void play(void)
{
    watchdog_enable(8000, true);
    sound_run();
    saves_load(kept);
    lean_options_load(kept);
    if (demo) lean_demo_start();
    lean_run(jack_data);
    boot_into(BOOT_GAME);                       /* over: from the title */
}

static void card(void)
{
    pad_picture_none();
    pad_card_begin();
    pad_card_line('K', "SCOPE CLOCK");
    pad_card_line('T', "JACK IN THE DARK");
    pad_card_line('L', "A\tlook, take");
    pad_card_line('L', "B held\trun");
    pad_card_line('L', "B\tback");
    pad_card_line('L', "START\tthings");
    pad_card_line('L', "VOLUME\tsound");
    pad_card_line('L', "MENU\tmenu");
    pad_card_send();
}

int main(void)
{
    static struct stream_cfg cfg;

    if (watchdog_hw->scratch[0] == FAULT) { fault[0] = watchdog_hw->scratch[1]; fault[1] = watchdog_hw->scratch[2]; }
    demo = watchdog_hw->scratch[0] == DEMO;
    watchdog_hw->scratch[0] = 0;
    stdio_init_all();
    const bool stored = settings_load();        /* the clock's: only read */
    calib_cfg(&cfg);
    doomlines_wide = !settings.round;             /* the menu's SCREEN: TUBE or SCOPE */
    saves_begin();
    beam_start(&cfg);
    picture_text("JACK IN THE DARK", "LOADING");
    sound_start();
    if (cyw43_arch_init()) printf("no radio\n");
    else { pad_init(); card(); }
    printf("jack: %u MHz, settings %s\n", (unsigned)(clock_get_hz(clk_sys) / 1000000), stored ? "from the flash" : "default");
    for (size_t i = 0; i < sizeof stack / sizeof stack[0]; i++) stack[i] = UNUSED;
    __asm volatile("msr msplim, %1\n msr msp, %0\n bx %2" : : "r"(stack + sizeof stack / sizeof stack[0]), "r"(stack), "r"(play));
    __builtin_unreachable();
}
