/*
 * The picture over USB, in the format of the clock's viewer (../controller/src/system/viewer.h, a frame "F"). That one
 * keeps a whole packet twice, 33 KB; here there are 3 KB left. So a frame goes out in small pieces straight from the
 * display list, while Doom waits for its next tic: the beam's three lists give each one at least a frame's time.
 * GPL-2.0-or-later, as Doom.
 */
#include "usbview.h"

#include <stdio.h>

#include "pico/stdio.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "doomlines.h"
#include "scope.h"

#define SLOW_US 200000

static bool on;
static const struct scope_dl *next, *now;       /* waiting, being sent */
static uint32_t at, size;                       /* in the packet's payload */
static uint8_t sum, head[8];
static uint32_t sent, skipped, cut;

bool usbview_key(int c)
{
    if (c != 0x02 && c != 0x03) return false;
    usbview_idle(0);
    on = c == 0x02;
    next = NULL;
    printf("viewer %s\n", on ? "on: packets follow" : "off");
    return true;
}

void usbview_frame(const struct scope_dl *dl)
{
    if (!on) return;
    if (next) skipped++;
    next = dl;
}

static int esc(uint8_t *p, uint8_t b)           /* no 0xFD to 0xFF inside a packet */
{
    if (b < 0xFD) { *p = b; return 1; }
    p[0] = 0xFD;
    p[1] = (uint8_t)(b - 0xFD);
    return 2;
}

static uint8_t byte(uint32_t i)
{
    if (i < sizeof head) return head[i];
    if (i < size - 1) return ((const uint8_t *)now->items)[i - sizeof head];
    /* the flags: the screen, viewer.h */
#ifdef SCOPE_TUBE_DG7_74A
    return doomlines_wide ? 0x0A : 0x0E;
#else
    return doomlines_wide ? 0x02 : 0x06;
#endif
}

/* As much as fits now; false: nothing did */
static bool some(void)
{
    uint8_t p[128];
    int n = 0;
    uint32_t room = tud_cdc_write_available();

    if (!now) {
        if (!next || room < 16) return false;
        const uint32_t t = time_us_32(), orbits = (uint32_t)scope_dl_orbits(next), k = (uint32_t)next->n;

        now = next;
        next = NULL;
        for (int i = 0; i < 4; i++) head[i] = (uint8_t)(t >> 8 * i);
        head[4] = (uint8_t)k; head[5] = (uint8_t)(k >> 8);
        head[6] = (uint8_t)orbits; head[7] = (uint8_t)(orbits >> 8);
        size = sizeof head + k * sizeof now->items[0] + 1;
        at = sum = 0;
        p[n++] = 0xFE; p[n++] = 'V'; p[n++] = 'F';
        n += esc(p + n, (uint8_t)size);
        n += esc(p + n, (uint8_t)(size >> 8));
    }
    if (room > sizeof p) room = sizeof p;
    for (; at < size && (uint32_t)n + 2 <= room; at++) {
        const uint8_t b = byte(at);

        sum = (uint8_t)(sum + b);
        n += esc(p + n, b);
    }
    if (at == size && (uint32_t)n + 2 <= room) {
        n += esc(p + n, sum);
        now = NULL;
        sent++;
    }
    if (n) stdio_put_string((const char *)p, n, false, false);
    return n > 0;
}

void usbview_idle(uint32_t us)
{
    const uint32_t a = time_us_32();

    if (on && !stdio_usb_connected()) { on = false; next = now = NULL; }
    if (!on) { if (us) sleep_us(us); return; }
    if (!us) {
        next = NULL;
        while (now && time_us_32() - a < SLOW_US) some();
        if (now) { now = NULL; on = false; }    /* nobody reads */
        return;
    }
    while (time_us_32() - a < us) if (!some()) sleep_us(50);
}

void usbview_reuse(const struct scope_dl *dl)
{
    if (next == dl) { next = NULL; skipped++; }
    if (now == dl) { cut++; usbview_idle(0); }  /* the rest at once */
}

void usbview_stats(uint32_t *s, uint32_t *k, uint32_t *c) { *s = sent; *k = skipped; *c = cut; sent = skipped = cut = 0; }
