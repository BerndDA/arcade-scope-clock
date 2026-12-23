/* To the clock's VIDEO scene, see clock.h. GPL-2.0-or-later. */
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <math.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "clock.h"

#define PORT     5004
#define ASK_MS   500
#define LOST_MS  5000
#define BRIGHT   48             /* beam time per length, 1/16 (VICE's) */
#ifndef CLOCK_ORBITS            /* Super Mario Kart's sender is this one, too: 60 a second */
#define CLOCK_ORBITS 850        /* a frame of Doom's 35 a second has 892; some for the moves between */
#endif
#define W        320
#define H        200
#define STEPS    512

int clock_delay = 40;
void (*clock_says)(const char *text);
static int sock = -1, known, open_, fixed, sid, pcm, wide;
static struct sockaddr_in at, want;
static uint32_t heard, asked, frame;

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v & 0xffff); put16(p + 2, v >> 16); }
static void put_float(uint8_t *p, float f) { uint32_t v; memcpy(&v, &f, 4); put32(p, v); }
static void to(const struct sockaddr_in *a, const void *p, size_t n) { sendto(sock, p, n, 0, (const struct sockaddr *)a, sizeof *a); }

int clock_start(const char *address)
{
    const int on = 1;

    if ((sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) return -1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    want.sin_family = AF_INET;
    want.sin_port = htons(PORT);
    if (address && *address) {
        if (inet_pton(AF_INET, address, &want.sin_addr) != 1) return -1;
        fixed = 1;
    }
    return 0;
}

static void ask_all(void)
{
    struct ifaddrs *all, *i;

    if (getifaddrs(&all) < 0) return;
    for (i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !i->ifa_broadaddr || !(i->ifa_flags & IFF_BROADCAST) || !(i->ifa_flags & IFF_UP)) continue;
        want.sin_addr = ((struct sockaddr_in *)i->ifa_broadaddr)->sin_addr;
        to(&want, "SVU?", 4);
    }
    freeifaddrs(all);
}

int clock_poll(uint32_t ms)
{
    char m[512];
    struct sockaddr_in from;
    socklen_t len = sizeof from;
    ssize_t n;

    if (sock < 0) return 0;
    while ((n = recvfrom(sock, m, sizeof m - 1, 0, (struct sockaddr *)&from, &len)) >= 0) {
        len = sizeof from;
        if (known && from.sin_addr.s_addr != at.sin_addr.s_addr) continue;
        if (n >= 4 && (!memcmp(m, "SVU!", 4) || !memcmp(m, "SVU-", 4))) {
            const int o = m[3] == '!';

            if (!known || o != open_) printf("clock: %s, %s\n", inet_ntoa(from.sin_addr), o ? "its VIDEO scene is open" : "in another scene: it switches to VIDEO");
            at = from;
            known = 1;
            open_ = o;
            m[n] = 0;
            sid = strstr(m, ", sid") != NULL;
            pcm = strstr(m, ", pcm") != NULL;
            wide = strstr(m, ", wide") != NULL;
            heard = ms;
        } else if (known) {                                     /* its statistics, once a second */
            heard = ms;
            m[n] = 0;
            if (clock_says) clock_says(m);
        }
    }
    if (known && ms - heard > LOST_MS) {
        fprintf(stderr, "clock: no answer any more\n");
        known = open_ = 0;
    }
    if (!asked || ms - asked >= (open_ ? 2 * ASK_MS : ASK_MS)) {
        asked = ms ? ms : 1;
        if (known) to(&at, "SVU?", 4);
        else if (fixed) to(&want, "SVU?", 4);
        else ask_all();
    }
    return open_;
}

/* About how many orbits a frame takes, as the clock will count them (scope_dl's repeats) */
static int orbits(const doomlines_shape_t *s, int n, int bright)
{
    int sum = 0;

    for (int i = 0; i < n; i++) {
        const float *v = s[i].v, len = s[i].kind == DOOMLINES_LINE ? hypotf(v[2] - v[0], v[3] - v[1]) : 4.5f * (v[2] + v[3]) / 2.0f;
        const float r = roundf(len / 0.45f * (s[i].part == DOOMLINES_DIM ? 1.0f : (float)bright / 16.0f));

        sum += r < 1.0f ? 1 : r > 16.0f ? 16 : (int)r;
    }
    return sum;
}

int clock_sid(void) { return open_ && sid; }
int clock_pcm(void) { return open_ && pcm; }
int clock_wide(void) { return open_ && wide; }

static void shapes(uint32_t ms, const doomlines_shape_t *s, int n, unsigned flags)
{
    uint8_t p[22 + 144 * 10] = "SVS1";
    int bright = BRIGHT;

    if (!open_) return;
    while (bright > 8 && orbits(s, n, bright) > CLOCK_ORBITS) bright -= 2;    /* full of strokes: each a little darker */
    put32(p + 4, frame++);
    put32(p + 8, ms + clock_delay);
    put16(p + 12, (unsigned)n);
    put16(p + 18, clock_delay);
    put16(p + 20, (unsigned)bright | flags);
    for (int i = 0; i < n; i += 144) {
        const int m = n - i < 144 ? n - i : 144;

        put16(p + 14, (unsigned)i);
        put16(p + 16, (unsigned)m);
        for (int j = 0; j < m; j++) {
            const doomlines_shape_t *a = &s[i + j];
            uint8_t *b = p + 22 + 10 * j;

            b[0] = (uint8_t)(a->kind | (a->part == DOOMLINES_DIM ? 0x80 : 0));
            b[1] = a->mask;
            for (int k = 0; k < 4; k++) put16(b + 2 + 2 * k, (unsigned)lrintf(fmaxf(-32767.0f, fminf(32767.0f, a->v[k] * 8192.0f))) & 0xffff);
        }
        to(&at, p, (size_t)(22 + 10 * m));
    }
}

void clock_shapes(uint32_t ms, const doomlines_shape_t *s, int n) { shapes(ms, s, n, 0); }
void clock_shapes_wide(uint32_t ms, const doomlines_shape_t *s, int n) { shapes(ms, s, n, 0x8000); }

/* The SID's writes: a packet a frame, with those of the last three again: one lost, or two, isn't heard */
#define KEEP 1024
#define AGAIN 3
static struct { uint32_t ms, us; uint8_t reg, val; } writes[KEEP];
static uint32_t nwrites, sent[AGAIN + 1];              /* free-running; where the last packets' new ones began */

void clock_write(uint32_t ms, uint32_t us, uint8_t reg, uint8_t val)
{
    writes[nwrites % KEEP].ms = ms;
    writes[nwrites % KEEP].us = us;
    writes[nwrites % KEEP].reg = reg;
    writes[nwrites++ % KEEP].val = val;
}

void clock_sound(uint32_t ms, int chip)
{
    uint8_t p[20 + 4 * 340] = "SVR1";
    uint32_t from = sent[0], base;
    unsigned n = 0;

    if (!open_) return;
    if (nwrites - from > 340) from = nwrites - 340;
    base = from != nwrites ? writes[from % KEEP].ms : ms;
    for (uint32_t i = from; i != nwrites; i++, n++) {
        const uint32_t at_ = ((writes[i % KEEP].ms - base) * 1000 + writes[i % KEEP].us) / 10;

        put16(p + 20 + 4 * n, at_ > 65535 ? 65535 : at_);
        p[22 + 4 * n] = writes[i % KEEP].reg;
        p[23 + 4 * n] = writes[i % KEEP].val;
    }
    put32(p + 4, from);
    put32(p + 8, base + (uint32_t)clock_delay);
    put16(p + 12, n);
    p[14] = chip == 8580;
    to(&at, p, 20 + 4 * n);
    memmove(sent, sent + 1, AGAIN * sizeof sent[0]);
    sent[AGAIN] = nwrites;
}

void clock_samples(uint32_t ms, uint32_t first, const uint8_t *s, int n, uint32_t hz)
{
    uint8_t p[20 + 1400] = "SVA1";

    if (!open_ || n <= 0 || n > 1400) return;
    put32(p + 4, first);
    put32(p + 8, ms + (uint32_t)clock_delay);
    put16(p + 12, (unsigned)n);
    put32(p + 16, hz);
    memcpy(p + 20, s, (size_t)n);
    to(&at, p, 20 + (size_t)n);
}

/* The picture: an orbit a line, out a quarter of a line above its middle and back as much below, dithered with the
   settings of VICE and DOSBox (picture.cpp there has the reasons) */
static float noise(void)
{
    static uint32_t x = 2463534242u;

    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return (float)(x >> 8) / 16777216.0f - 0.5f;
}

void clock_picture(uint32_t ms, const uint8_t *grey)
{
    static float sine[STEPS], x[STEPS], span[STEPS], light[H][W + 1], err[STEPS], lo = 0.0f, hi = 255.0f;
    static uint8_t bits[H][STEPS / 8];
    const float pi = 3.14159265f, e = 0.25f * pi / 2.0f, a = 0.95f, b = a * 0.75f;
    uint8_t p[36 + 22 * 64] = "SVU1";
    int count[256] = { 0 }, l = 0, h = 255, m;
    float table[256], run = 0.0f;

    if (!open_) return;
    if (span[0] == 0.0f) for (int k = 0; k < STEPS; k++) {
        const float phi = ((float)k + 0.5f) * 2.0f * pi / STEPS - 1.2f * pi / 180.0f;

        sine[k] = sinf(phi);
        x[k] = (1.0f - cosf(phi)) / 2.0f * W;
        span[k] = fmaxf(fabsf(sine[k]) * pi / STEPS * W, 1.0f);
    }
    for (int i = 0; i < W * H; i++) count[grey[i]]++;
    for (m = count[0]; l < 255 && m <= W * H / 200; m += count[++l]) {}
    for (m = count[255]; h > 0 && m <= W * H / 200; m += count[--h]) {}
    if (l > 96) l = 96;
    lo += ((float)l - lo) * 0.1f;
    hi += (fmaxf((float)h, (float)l + 64.0f) - hi) * 0.1f;
    for (int i = 0; i < 256; i++) table[i] = powf(fmaxf(0.0f, fminf(1.0f, ((float)i - lo) / (hi - lo))), 1.6f);
    for (int y = 0; y < H; y++) for (int c = 0; c < W; c++) light[y][c + 1] = light[y][c] + table[grey[y * W + c]];
    memset(bits, 0, sizeof bits);
    for (int k = 0; k < STEPS; k++) err[k] = noise();
    for (int i = 0; i < H; i++) for (int k = 0; k < STEPS; k++) {
        int row = (int)((float)i + 0.5f - e * sine[k]);
        const float *s = light[row < 0 ? 0 : row > H - 1 ? H - 1 : row];
        const float u = fmaxf(x[k] - span[k] / 2.0f, 0.0f), v = fminf(x[k] + span[k] / 2.0f, W);
        const int ui = u > W - 1 ? W - 1 : (int)u, vi = v > W - 1 ? W - 1 : (int)v;
        float g = (s[vi] + (v - (float)vi) * (s[vi + 1] - s[vi]) - s[ui] - (u - (float)ui) * (s[ui + 1] - s[ui])) / span[k] * fabsf(sine[k]);
        const int dark = g <= 0.0f;

        g += 0.6f * run + 0.4f * err[k];
        const int on = !dark && g >= 0.5f + 0.5f * noise();
        if (on) bits[i][k >> 3] |= (uint8_t)(1 << (k & 7));
        run = err[k] = g - (on ? 1.0f : 0.0f);
    }
    put32(p + 4, frame++);
    put32(p + 8, ms + clock_delay);
    put16(p + 12, H);
    put16(p + 14, STEPS);
    put16(p + 20, 1);
    put16(p + 22, clock_delay);
    put_float(p + 24, a);
    put_float(p + 28, b);
    put_float(p + 32, 2.0f * e / H * b);
    for (int i = 0; i < H; i += 22) {
        const int n = H - i < 22 ? H - i : 22;

        put16(p + 16, (unsigned)i);
        put16(p + 18, (unsigned)n);
        memcpy(p + 36, bits[i], (size_t)n * 64);
        to(&at, p, (size_t)(36 + n * 64));
    }
}

void clock_stop(void)
{
    if (sock < 0) return;
    for (int i = 0; i < 3 && open_; i++) { to(&at, "SVU.", 4); usleep(20000); }
    close(sock);
    sock = -1;
    open_ = 0;
}
