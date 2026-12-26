/*
 * Doom on the clock's Pico 2 W: the engine and its strokes on core 0, the beam on core 1, the gamepad over Bluetooth,
 * its sounds by the SIDKick's DAC mode. The beam, the pad, the SID's bus and the clock's settings are the clock's own
 * code (../controller/src). Over USB: README.md has the keys. GPL-2.0-or-later, as Doom.
 */
#include <setjmp.h>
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
#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "d_main.h"
#include "g_game.h"

#include "keys.h"
#include "doomlines.h"
#include "lite.h"
#include "measure.h"
#include "picture.h"
#include "usbview.h"

const uint8_t *lite_wad = (const uint8_t *)(XIP_BASE + WAD_OFFSET);
extern boolean singletics;
extern int doomlines_most[5];

static uint32_t zone[ZONE_KB * 256];
void *lite_zone(int *size) { *size = (int)sizeof zone; return zone; }

static jmp_buf out;
static char failed[160];
void lite_fail(const char *m) { snprintf(failed, sizeof failed, "%s", m); longjmp(out, 1); }
/* QUIT GAME: back to the clock, which the boot loader fetches from the server (../boot) */
void lite_quit(void)
{
    sid_bus_mute(true);
    picture_text("THE CLOCK", "LOADING");
    /* the gamepad's files first, if it has some: it needs 2 to 5 s to join the Wi-Fi */
    uint32_t ip = 0;
    BOOT_FROM = 0;
    if (settings.ssid[0] && pad_files(NULL) != PAD_FILES_NONE) {
        pad_files_ask(settings.ssid, settings.pass);
        for (int i = 0; i < 180 && pad_files(&ip) == PAD_FILES_ASKED; i++) { watchdog_update(); sleep_ms(50); }
        if (pad_files(&ip) == PAD_FILES_SERVES) BOOT_FROM = ip;
    }
    pad_sleep(true);                            /* else the pad holds on to this connection for its 4 s */
    sleep_ms(150);
    boot_into(BOOT_CLOCK);
}
/* 4 KB for the SDK while the radio starts, before Doom has its zone */
void *doom_early_malloc(size_t n) { return n <= sizeof zone ? zone : NULL; }
void doom_early_free(void *p) { (void)p; }

/* No files: newlib asks for these two (rename, remove in g_game.c) */
int _link(const char *a, const char *b) { (void)a; (void)b; return -1; }
int _unlink(const char *a) { (void)a; return -1; }

/* ------------------------------------------------------------------ sound */

#define LEAD_US 15000           /* mixed ahead */

/* Every 5 ms, by an interrupt of its own below all others, so music goes on while a frame or a level takes its time:
   what is due in the next LEAD_US, to the queue of the SID's bus */
static uint32_t mix_most, mix_sum, mix_since;
static void sound_mix(void)
{
    static uint32_t due, part;                  /* the next sample's time, and 1/11025 us of it */
    static bool on;
    const uint32_t a = time_us_32();
    uint8_t s[32];

    if (!on) due = time_us_32() + 1000;         /* silence: nothing is sent, the DAC keeps its middle */
    if ((int32_t)(due - time_us_32()) < 0) due = time_us_32();      /* behind: a level was loaded */
    while ((int32_t)(due - time_us_32()) < LEAD_US) {
        on = lite_sound_mix(s, sizeof s);
        if (!on) break;
        for (size_t i = 0; i < sizeof s; i++) {
            sid_bus_queue(due, 0x18, s[i]);
            part += 1000000;
            due += part / LITE_SOUND_HZ;
            part %= LITE_SOUND_HZ;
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
    static repeating_timer_t timer;
    mix_irq = (uint)user_irq_claim_unused(true);
    irq_set_exclusive_handler(mix_irq, sound_mix);
    irq_set_priority(mix_irq, PICO_LOWEST_IRQ_PRIORITY);
    irq_set_enabled(mix_irq, true);
    mix_since = time_us_32();
    add_repeating_timer_ms(-5, sound_tick, NULL, &timer);
}

/* ------------------------------------------------------------------- Doom */

uint32_t DG_GetTicksMs(void) { return to_ms_since_boot(get_absolute_time()); }
static uint32_t slept;
void DG_SleepMs(uint32_t ms)
{
    const uint32_t a = time_us_32();

    usbview_idle(ms * 1000);
    slept += time_us_32() - a;
}
/* The time since the last call without the sleep in it */
static uint32_t work_us(void)
{
    static uint32_t last;
    const uint32_t now = time_us_32(), us = now - last - slept;

    last = now;
    slept = 0;
    return us;
}

uint32_t measure_us(void) { return time_us_32(); }
int measure_strokes(int *orbits)
{
    watchdog_update();
    const int n = picture_frame();

    *orbits = picture_orbits();
    return n < 0 ? 0 : n;
}

/* The SID board's speaker, in the options instead of the graphic detail: the clock's own setting, kept */
static void speaker(int choice)
{
    (void)choice;
    settings.speaker_off = !settings.speaker_off;
    doomlines_speaker = !settings.speaker_off;
    sid_bus_speaker(!settings.speaker_off);
    settings_save();
}

/* What we can't do: files; Nightmare, which writes into tables that are in the flash; the view's settings */
static void menus(void)
{
    typedef struct { short status; char name[10]; void (*routine)(int); char key; } item_t;
    extern item_t MainMenu[], NewGameMenu[], OptionsMenu[];

    MainMenu[2].status = MainMenu[3].status = -1;
    NewGameMenu[4].status = -1;
    OptionsMenu[3].status = OptionsMenu[5].status = -1;
    OptionsMenu[2].routine = speaker;
    doomlines_speaker = !settings.speaker_off;
}

/* A crash: where, into the watchdog's registers, and start again (as ../controller/src/system/main.c); so does a game
   that hangs for 8 s. arm-none-eabi-addr2line -e build/scope_doom.elf tells the line */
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

static struct { uint32_t frames, us, most; } work;

static void stats(void)
{
    struct beam_stats b;
    struct sid_bus_stats s;
    size_t i = 0;
    const uint32_t n = work.frames ? work.frames : 1;

    while (stack[i] == UNUSED) i++;
    if (fault[0]) printf("started again after a crash: pc %08x, lr %08x\n", (unsigned)fault[0], (unsigned)fault[1]);
    beam_get_stats(&b, 1);
    sid_bus_get_stats(&s, true);
    printf("frames %u, %.1f ms each, most %.1f | orbits %d, frames made darker %d | refill %u us, late %u | sound late %u us, dropped %u | stack %u of %u | pad %s\n",
           (unsigned)work.frames, (double)((float)work.us / (float)n / 1000.0f), (double)((float)work.most / 1000.0f), picture_orbits(), picture_crowded(),
           (unsigned)b.fill_us, (unsigned)b.late, (unsigned)s.late_max, (unsigned)s.dropped, (unsigned)(sizeof stack - 4 * i), (unsigned)sizeof stack, pad_get().connected ? "there" : "not there");
    printf("sound: %.1f %% of the time, most %u us at once, queued at most %u\n", (double)(100.0f * (float)mix_sum / (float)(time_us_32() - mix_since)), (unsigned)mix_most, (unsigned)s.queued_max);
    mix_most = mix_sum = 0;
    mix_since = time_us_32();
    printf("picture for %s, the clock is set to %s\n", doomlines_wide ? "a scope" : "the tube", settings.round ? "TUBE" : "SCOPE");
    uint32_t sent, skipped, cut;
    usbview_stats(&sent, &skipped, &cut);
    printf("viewer: frames sent %u, skipped %u, hurried %u\n", (unsigned)sent, (unsigned)skipped, (unsigned)cut);
    printf("most: strokes %d, wall pieces %d, posts %d, covers %d, things %d\n", doomlines_most[0], doomlines_most[1], doomlines_most[2], doomlines_most[3], doomlines_most[4]);
    memset(&work, 0, sizeof work);
}

static void measure(void)
{
    singletics = true;
    for (int d = 1; d <= 3; d++) measure_demo(d);
    for (int m = 1; m <= 9; m++) measure_level(m, 140);
    singletics = false;
    D_StartTitle();
    doomlines_wide = !settings.round;
    stats();
    printf("done\n");
}

static void console(void)
{
    static char before;
    const int c = getchar_timeout_us(0);

    if (c == PICO_ERROR_TIMEOUT || usbview_key(c)) return;
    usbview_idle(0);                            /* no line inside a packet */
    if (before == 'k') {                        /* a key, down and up */
        const unsigned char k = c == 'E' ? KEY_ESCAPE : c == 'N' ? KEY_ENTER : c == 'U' ? KEY_UPARROW : c == 'D' ? KEY_DOWNARROW : c == 'L' ? KEY_LEFTARROW : c == 'R' ? KEY_RIGHTARROW
            : c == 'T' ? KEY_TAB : c == 'F' ? KEY_FIRE : c == 'S' ? KEY_USE : (unsigned char)c;

        keys_press(k, 1);
        keys_press(k, 0);
        before = 0;
        return;
    }
    if (before == 'l' && c >= '1' && c <= '9') G_DeferedInitNew(sk_hard, 1, c - '0');
    if (before == 'd' && c >= '1' && c <= '3') { static char name[] = "demo1"; name[4] = (char)c; G_DeferedPlayDemo(name); }
    before = (char)c;
    if (c == 'R' || c == 'W') doomlines_wide = c == 'W';        /* the round picture, a scope's: until the next start */
    if (c == 's') stats();
    if (c == 'm') measure();
    if (c == 'p') picture_print();
    if (c == 'x') G_ExitLevel();
    if (c == 'c') lite_quit();
    if (c == 'v') gameaction = ga_victory;     /* the episode's end */
}

static void play(void)
{
    if (setjmp(out)) {
        printf("stopped: %s\n", failed);
        for (;;) {
            picture_text("DOOM STOPPED", failed);
            watchdog_update();
            pad_poll();
            if (getchar_timeout_us(0) != PICO_ERROR_TIMEOUT) printf("stopped: %s\n", failed);
            sleep_ms(100);
        }
    }
    measure_start();
    singletics = false;
    watchdog_enable(8000, true);
    menus();
    for (;;) {
        watchdog_update();
        console();
        pad_poll();
        keys_poll();
        doomgeneric_Tick();                     /* waits for the next tic */
        picture_frame();
        const uint32_t us = work_us();
        work.frames++;
        work.us += us;
        if (us > work.most) work.most = us;
    }
}

static void card(void)
{
    pad_picture_none();
    pad_card_begin();
    pad_card_line('K', "SCOPE CLOCK");
    pad_card_line('T', "DOOM");
    pad_card_line('L', "A\tfire");
    pad_card_line('L', "B\topen, use");
    pad_card_line('L', "B held\tsideways");
    pad_card_line('L', "SELECT\tnext weapon");
    pad_card_line('L', "START\tmap");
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
    doomlines_wide = !settings.round;           /* the menu's SCREEN: TUBE or SCOPE */
    beam_start(&cfg);
    picture_text("DOOM", "LOADING");
    sound_start();
    if (cyw43_arch_init()) printf("no radio\n");
    else { pad_init(); card(); }
    printf("doom: %u MHz, settings %s\n", (unsigned)(clock_get_hz(clk_sys) / 1000000), stored ? "from the flash" : "default");
    for (size_t i = 0; i < sizeof stack / sizeof stack[0]; i++) stack[i] = UNUSED;
    __asm volatile("msr msplim, %1\n msr msp, %0\n bx %2" : : "r"(stack + sizeof stack / sizeof stack[0]), "r"(stack), "r"(play));
    __builtin_unreachable();
}
