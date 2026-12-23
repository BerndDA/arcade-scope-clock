/*
 * The picture over USB, in the format of the clock's viewer (../controller/src/system/viewer.h, a frame "F"). That one
 * keeps a whole packet twice, 33 KB; here there are 3 KB left. So a frame goes out in small pieces straight from the
 * display list, while Doom waits for its next tic: the beam's three lists give each one at least a frame's time.
 * With USBVIEW_SID the SID's writes go out between the frames ("R", "S"). GPL-2.0-or-later, as Doom.
 */
#include "usbview.h"

#include <stdio.h>

#include "pico/stdio.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "scope.h"

#define SLOW_US 200000

static bool on, wide;
static const struct scope_dl *next, *now;       /* waiting, being sent */
static uint32_t at, size;                       /* in the packet's payload */
static uint8_t sum, head[10];
static uint32_t sent, skipped, cut;
static char kind;                               /* of the packet being sent: 'F' (now), 'S', 'R'; 0: none */

#ifdef USBVIEW_SID
static struct { uint32_t due; uint8_t reg, val; } sid[USBVIEW_SID];
static uint32_t sid_put, sid_got, sid_n, lost;  /* counting on; sid_n: in the packet */
static uint8_t shadow[25], chip;                /* the registers as they are: the page's SID begins with them */
static bool reset;

void usbview_sid(uint32_t due_us, uint8_t reg, uint8_t val)
{
    if (reg > 24) return;
    shadow[reg] = val;
    if (!on) return;
    if (sid_put - sid_got >= USBVIEW_SID) { lost++; return; }
    sid[sid_put % USBVIEW_SID].due = due_us;
    sid[sid_put % USBVIEW_SID].reg = reg;
    sid[sid_put++ % USBVIEW_SID].val = val;
}
void usbview_sid_chip(bool is8580) { chip = is8580 ? 0x30 : 0x10; }
uint32_t usbview_sid_lost(void) { const uint32_t n = lost; lost = 0; return n; }

static void sid_begin(void)
{
    sid_got = sid_put;
    reset = true;
    for (uint8_t r = 0; r < 25; r++) usbview_sid(time_us_32(), r, shadow[r]);
}
#else
#define chip 0
#endif

bool usbview_key(int c)
{
    if (c != 0x02 && c != 0x03) return false;
    usbview_idle(0);
    on = c == 0x02;
    next = NULL;
#ifdef USBVIEW_SID
    if (on) sid_begin();
#endif
    printf("viewer %s\n", on ? "on: packets follow" : "off");
    return true;
}

void usbview_frame(const struct scope_dl *dl, bool scope)
{
    wide = scope;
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
#ifdef USBVIEW_SID
    if (kind == 'S') {
        if (i < 10) return head[i];
        const uint32_t k = (sid_got + (i - 10) / 6) % USBVIEW_SID, b = (i - 10) % 6;
        return b < 4 ? (uint8_t)(sid[k].due >> 8 * b) : b == 4 ? sid[k].reg : sid[k].val;
    }
#endif
    if (i < 8) return head[i];
    if (i < size - 1) return ((const uint8_t *)now->items)[i - 8];
    /* the flags: the screen, viewer.h */
#ifdef SCOPE_TUBE_DG7_74A
    return (uint8_t)(chip | (wide ? 0x0A : 0x0E));
#else
    return (uint8_t)(chip | (wide ? 0x02 : 0x06));
#endif
}

/* As much as fits now; false: nothing did */
static bool some(void)
{
    uint8_t p[128];
    int n = 0;
    uint32_t room = tud_cdc_write_available();

    if (!kind) {
        const uint32_t t = time_us_32();

        if (room < 16) return false;
        for (int i = 0; i < 4; i++) head[i] = (uint8_t)(t >> 8 * i);
#ifdef USBVIEW_SID
        if (reset) {
            reset = false;
            kind = 'R';
            size = 0;
        } else if (sid_put != sid_got) {        /* before the next frame: they have a time to be heard at */
            sid_n = sid_put - sid_got;
            kind = 'S';
            for (int i = 0; i < 4; i++) head[4 + i] = (uint8_t)(1000000u >> 8 * i);
            head[8] = (uint8_t)sid_n; head[9] = (uint8_t)(sid_n >> 8);
            size = 10 + 6 * sid_n;
        } else
#endif
        if (next) {
            const uint32_t orbits = (uint32_t)scope_dl_orbits(next), k = (uint32_t)next->n;

            kind = 'F';
            now = next;
            next = NULL;
            head[4] = (uint8_t)k; head[5] = (uint8_t)(k >> 8);
            head[6] = (uint8_t)orbits; head[7] = (uint8_t)(orbits >> 8);
            size = 8 + k * sizeof now->items[0] + 1;
        } else return false;
        at = sum = 0;
        p[n++] = 0xFE; p[n++] = 'V'; p[n++] = (uint8_t)kind;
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
        if (kind == 'F') sent++;
#ifdef USBVIEW_SID
        if (kind == 'S') sid_got += sid_n;
#endif
        now = NULL;
        kind = 0;
    }
    if (n) stdio_put_string((const char *)p, n, false, false);
    return n > 0;
}

void usbview_idle(uint32_t us)
{
    const uint32_t a = time_us_32();

    if (on && !stdio_usb_connected()) { on = false; next = now = NULL; kind = 0; }
    if (!on) { if (us) sleep_us(us); return; }
    if (!us) {
        next = NULL;
        while (kind && time_us_32() - a < SLOW_US) some();
        if (kind) { now = NULL; kind = 0; on = false; }    /* nobody reads */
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
