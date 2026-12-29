/* The demo, see jackdemo.h. GPL-2.0-or-later, as FITD */
#include "common.h"

#include "jackdemo.h"

/* Pairs: the keys held (1 up, 2 down, 4 left, 8 right, 16 space, 32 the inventory), for how many frames */
static const uint8_t KEYS[] = {
#include "jackdemo_keys.inc"
};
static bool on;

void jackdemo_start(void) { on = true; }
bool jackdemo_on(void) { return on; }

unsigned jackdemo_frame(unsigned ticks)
{
    static size_t at;
    static unsigned held;

    if (!on) return ticks;
    const uint8_t k = at + 1 < sizeof KEYS ? KEYS[at] : 0;
    JoyD = (char)(k & 15);
    Click = (char)(k >> 4 & 1);
    key = (char)(k & 32 ? 0x1c : 0);
    if (at + 1 < sizeof KEYS && ++held >= KEYS[at + 1]) { at += 2; held = 0; }
    return JACKDEMO_TICKS;
}

int jack_rand(void)
{
    static uint32_t s = 1;

    s = s * 1103515245u + 12345u;
    return (int)(s >> 16 & 0x7fff);
}
