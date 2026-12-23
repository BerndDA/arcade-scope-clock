/* The sound chip (../common/snes/schip.c) at its hardest: eight voices at the highest pitch, each modulated by the one
 * before, the echo as long as it gets. No game's data. The same numbers on the chip and on the Mac (test/bench.c) */
#pragma once
#include <stdint.h>
#include "schip.h"
void bench_start(struct schip *c, uint8_t *ram);
uint32_t bench_run(struct schip *c, uint32_t sum, int n);   /* n samples, by 32; the checksum goes on */
