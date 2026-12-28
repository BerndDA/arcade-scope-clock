/*
 * Wolfenstein 3D on the clock's Pico 2 W: the engine and its strokes on core 0, the beam on core 1, the gamepad over
 * Bluetooth, its sounds by the SIDKick's DAC mode. The beam, the pad, the SID's bus and the clock's settings are the
 * clock's own code (../controller/src), the way of it all is Doom's (../doom). Over USB: README.md has the keys.
 * GPL-2.0, as Intenseflow.
 */
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "calib.h"
#include "pad.h"
#include "settings.h"
#include "sid_bus.h"

#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "hardware/watchdog.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "boot.h"

#include "SDL_keys.h"
#include "keys.h"
#include "lean_game.h"
#include "picture.h"
#include "shapes.h"
#include "usbview.h"

extern const uint8_t wolf_data[];               /* data.S */

/* No files: newlib asks for this one (remove() in the engine) */
int _unlink(const char *a) { (void)a; return -1; }

/* ------------------------------------------------------------------ sound */

#define LEAD_US 15000           /* mixed ahead */

/* Every 5 ms, by an interrupt of its own below all others, so music goes on while a frame or a level takes its time:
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
   that hangs for 8 s. arm-none-eabi-addr2line -e build/scope_wolf.elf tells the line */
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

static bool in_level;
static uint32_t slept;
static struct { uint32_t frames, draw, draw_most, us, most; int strokes, orbits; } work;

static void stats(void)
{
    struct beam_stats b;
    struct sid_bus_stats s;
    size_t i = 0;
    const float n = work.frames ? (float)work.frames : 1.0f;
    const int *m = shapes_most();
    uint32_t sent, skipped, cut;

    while (stack[i] == UNUSED) i++;
    if (fault[0]) printf("started again after a crash: pc %08x, lr %08x\n", (unsigned)fault[0], (unsigned)fault[1]);
    beam_get_stats(&b, 1);
    sid_bus_get_stats(&s, true);
    printf("level %d, frames %u: %.1f ms each, most %.1f, of it strokes %.1f, most %.1f\n", lean_level(), (unsigned)work.frames, (double)((float)work.us / n / 1000.0f),
           (double)((float)work.most / 1000.0f), (double)((float)work.draw / n / 1000.0f), (double)((float)work.draw_most / 1000.0f));
    printf("detail %d, most: strokes %d, orbits %d, frames made darker %d; faces %d, things %d, covers %d\n", shapes_detail(false) + 1, work.strokes, work.orbits, picture_crowded(), m[0], m[1], m[2]);
    printf("refill %u us, late %u | sound late %u us, dropped %u | stack %u of %u | pad %s\n", (unsigned)b.fill_us, (unsigned)b.late, (unsigned)s.late_max, (unsigned)s.dropped,
           (unsigned)(sizeof stack - 4 * i), (unsigned)sizeof stack, pad_get().connected ? "there" : "not there");
    printf("sound: %.1f %% of the time, most %u us at once, queued at most %u\n", (double)(100.0f * (float)mix_sum / (float)(time_us_32() - mix_since)), (unsigned)mix_most, (unsigned)s.queued_max);
    mix_most = mix_sum = 0;
    mix_since = time_us_32();
    usbview_stats(&sent, &skipped, &cut);
    printf("viewer: frames sent %u, skipped %u, hurried %u\n", (unsigned)sent, (unsigned)skipped, (unsigned)cut);
    memset(&work, 0, sizeof work);
}

static int usb_key;                             /* one down by USB, until its time is over */
static uint32_t usb_since;
static void console(void)
{
    static char before;

    if (usb_key && time_us_32() - usb_since > 100000) { lean_key(usb_key, false); usb_key = 0; }
    if (usb_key) return;
    const int c = getchar_timeout_us(0);
    if (c == PICO_ERROR_TIMEOUT || usbview_key(c)) return;
    if (before == 'k') {                        /* a key, for a tenth of a second */
        usb_key = c == 'E' ? SDLK_ESCAPE : c == 'N' ? SDLK_RETURN : c == 'U' ? SDLK_UP : c == 'D' ? SDLK_DOWN : c == 'L' ? SDLK_LEFT : c == 'R' ? SDLK_RIGHT
            : c == 'F' ? SDLK_LCTRL : c == 'S' ? SDLK_SPACE : c == 'W' ? SDLK_PAGEUP : c;
        usb_since = time_us_32();
        lean_key(usb_key, true);
        before = 0;
        return;
    }
    before = (char)c;
    usbview_idle(0);                            /* no line inside a packet */
    if (c == 'R' || c == 'W') shapes_wide(c == 'W');            /* the round picture, a scope's: until the next start */
    if (c == 's') stats();
    if (c == 'p') picture_print();
    if (c == 'd') picture_detail();
    if (c == 'c') lean_quit();
}

void lean_poll(void)
{
    watchdog_update();
    pad_poll();
    console();
    keys_poll(in_level);
}

uint32_t SDL_GetTicks(void) { return to_ms_since_boot(get_absolute_time()); }
void SDL_Delay(uint32_t ms)
{
    const uint32_t a = time_us_32();

    do {
        const uint32_t left = ms * 1000 - (time_us_32() - a);

        lean_poll();
        usbview_idle(ms ? (left < 5000 ? left : 5000) : 0);
    } while (time_us_32() - a < ms * 1000);
    slept += time_us_32() - a;
}

void lean_shown(int what)
{
    static uint32_t last;
    const uint32_t a = time_us_32();

    watchdog_update();
    in_level = what == LEAN_LEVEL;
    const int n = picture_frame(in_level);
    const uint32_t now = time_us_32(), draw = now - a, us = now - last - slept;
    last = now;
    slept = 0;
    if (!in_level) return;
    work.frames++;
    work.draw += draw;
    work.us += us;
    if (draw > work.draw_most) work.draw_most = draw;
    if (us > work.most && work.frames > 1) work.most = us;
    if (n > work.strokes) work.strokes = n;
    if (picture_orbits() > work.orbits) work.orbits = picture_orbits();
}

/* QUIT: back to the clock, which lies beside us in the flash */
void lean_quit(void)
{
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

static void play(void)
{
    watchdog_enable(8000, true);
    shapes_buttons();
    sound_run();
    lean_run(wolf_data);
}

static void card(void)
{
    pad_picture_none();
    pad_card_begin();
    pad_card_line('K', "SCOPE CLOCK");
    pad_card_line('T', "WOLFENSTEIN 3D");
    pad_card_line('L', "A\tfire, yes");
    pad_card_line('L', "B\topen, no");
    pad_card_line('L', "B held\tsideways");
    pad_card_line('L', "SELECT\tnext weapon");
    pad_card_line('L', "START\tpause");
    pad_card_line('L', "VOLUME\trun, walk");
    pad_card_line('L', "MENU\tmenu");
    pad_card_send();
}

int main(void)
{
    static struct stream_cfg cfg;

    if (watchdog_hw->scratch[0] == FAULT) { fault[0] = watchdog_hw->scratch[1]; fault[1] = watchdog_hw->scratch[2]; }
    watchdog_hw->scratch[0] = 0;
    stdio_init_all();
    const bool stored = settings_load();        /* the clock's: only read */
    calib_cfg(&cfg);
    shapes_wide(!settings.round);               /* the menu's SCREEN: TUBE or SCOPE */
    beam_start(&cfg);
    picture_text("WOLFENSTEIN 3D", "LOADING");
    sound_start();
    if (cyw43_arch_init()) printf("no radio\n");
    else { pad_init(); card(); }
    printf("wolf: %u MHz, settings %s\n", (unsigned)(clock_get_hz(clk_sys) / 1000000), stored ? "from the flash" : "default");
    for (size_t i = 0; i < sizeof stack / sizeof stack[0]; i++) stack[i] = UNUSED;
    __asm volatile("msr msplim, %1\n msr msp, %0\n bx %2" : : "r"(stack + sizeof stack / sizeof stack[0]), "r"(stack), "r"(play));
    __builtin_unreachable();
}
