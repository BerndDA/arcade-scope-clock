/* The DAC: 32,000 stereo samples a second out of a ring, by DMA (or as many as dac_rate says) */
#pragma once
#include <stdint.h>

#define DAC_RING 1024       /* samples; 32 ms */
void dac_start(void);
uint32_t dac_played(void);  /* samples so far; to be asked at least each 30 ms */
/* hz samples a second; faster: so many steps of the divider, 73 ppm each at 44.1 kHz, to keep up with another clock */
void dac_rate(uint32_t hz, int faster);
void dac_put(uint32_t at, int16_t left, int16_t right);     /* the sample number `at` */
