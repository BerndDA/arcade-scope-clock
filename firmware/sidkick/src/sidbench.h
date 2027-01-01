/* A piece of a tune through the SID (sidchip.h), the same on the SIDKick and on the Mac (tools/sidtest.py) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
struct sidbench_write { uint16_t after; uint8_t adr, val; };   /* cycles since the one before; adr 0xff: only time */
#define SIDBENCH_HZ 1000000     /* cycles a second */
#define SIDBENCH_RATE 44100     /* samples a second */
#define SIDBENCH_PART 441
/* `step`: cycles at once, at most. sums: of each SIDBENCH_PART samples. now() for the longest part, or 0; returns that */
uint32_t sidbench(const struct sidbench_write *w, int n, int parts, bool is8580, int step, int32_t *sums, uint32_t (*now)(void));
