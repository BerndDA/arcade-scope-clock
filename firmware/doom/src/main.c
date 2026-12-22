/*
 * Doom's engine on the clock's Pico 2 W, step 2: no picture yet, its cost over USB (measure.c). The circle
 * generator's lines stay at rest, the beam dark. GPL-2.0-or-later, as Doom.
 */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

#include "doomgeneric.h"

#include "lite.h"
#include "measure.h"

const uint8_t *lite_wad = (const uint8_t *)(XIP_BASE + WAD_OFFSET);

static uint32_t zone[ZONE_KB * 256];
static jmp_buf out;
static uint32_t now;            /* the game's clock: a tic a frame, whatever the time */
uint32_t DG_GetTicksMs(void) { return ++now; }
void DG_SleepMs(uint32_t ms) { now += ms; }
int DG_GetKey(int *down, unsigned char *key) { (void)down; (void)key; return 0; }
void *lite_zone(int *size) { *size = (int)sizeof zone; return zone; }
uint32_t measure_us(void) { return time_us_32(); }
void lite_quit(void) {}
void lite_fail(const char *m) { printf("stopped: %s\n", m); longjmp(out, 1); }

/* The circle generator at rest, as the clock's firmware leaves it (../controller/src/output/beam.c, stop_output):
   LDAC and the DACs' chip selects high, the rest low, BLANK low is dark */
static void beam_dark(void)
{
    for (uint pin = 2; pin <= 8; pin++) { gpio_init(pin); gpio_put(pin, pin == 5); gpio_set_dir(pin, GPIO_OUT); }
    for (uint pin = 16; pin <= 19; pin++) { gpio_init(pin); gpio_put(pin, pin <= 17); gpio_set_dir(pin, GPIO_OUT); }
}

/* No files: newlib asks for these two (rename, remove in g_game.c) */
int _link(const char *a, const char *b) { (void)a; (void)b; return -1; }
int _unlink(const char *a) { (void)a; return -1; }

/* A stack of our own: the SDK's 4 KB are too few for Doom. Filled, to see how much is used */
static uint32_t stack[1024];

static void doom(void)
{
    static int next;            /* what failed isn't tried again */

    setjmp(out);
    if (!next) { next = 1; measure_start(); }
    while (next <= 12) {
        const int n = next++;

        if (n <= 3) measure_demo(n);
        else measure_level(n - 3, 350);
    }
    int i = 0;
    while (stack[i] == 0x5ac0ffee) i++;
    printf("stack: %d of %d bytes used\ndone\n", (int)(sizeof stack - 4 * (size_t)i), (int)sizeof stack);
    for (;;) sleep_ms(1000);
}

int main(void)
{
    beam_dark();
    stdio_init_all();
    while (!stdio_usb_connected()) sleep_ms(50);
    sleep_ms(200);
    printf("doom: %u MHz\n", (unsigned)(clock_get_hz(clk_sys) / 1000000));
    for (size_t i = 0; i < sizeof stack / sizeof stack[0]; i++) stack[i] = 0x5ac0ffee;
    __asm volatile("msr msplim, %1\n msr msp, %0\n bx %2" : : "r"(stack + 1024), "r"(stack), "r"(doom));
    __builtin_unreachable();
}
