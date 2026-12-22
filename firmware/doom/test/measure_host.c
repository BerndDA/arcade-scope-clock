/* src/measure.c on the Mac: its checksums are what the Pico's must be. GPL-2.0-or-later */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "doomgeneric.h"

#include "lite.h"
#include "measure.h"

const uint8_t *lite_wad;
static uint32_t now;
uint32_t DG_GetTicksMs(void) { return ++now; }
void DG_SleepMs(uint32_t ms) { now += ms; }
int DG_GetKey(int *down, unsigned char *key) { (void)down; (void)key; return 0; }
void *lite_zone(int *size) { return malloc((size_t)(*size = 6 << 20)); }
void lite_fail(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }
void lite_quit(void) {}
uint32_t measure_us(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000000 + t.tv_nsec / 1000);
}

int main(int argc, char **argv)
{
    static uint8_t wad[4 << 20] __attribute__((aligned(4)));
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;

    if (!f || !fread(wad, 1, sizeof wad, f)) lite_fail("usage: measure_host cut.bin");
    fclose(f);
    lite_wad = wad;
    measure_start();
    for (int d = 1; d <= 3; d++) measure_demo(d);
    for (int m = 1; m <= 9; m++) measure_level(m, 350);
    return 0;
}
