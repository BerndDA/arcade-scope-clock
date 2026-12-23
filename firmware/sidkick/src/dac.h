/* The DAC: 32,000 stereo samples a second out of a ring, by DMA */
#pragma once
#include <stdint.h>

#define DAC_RING 1024       /* samples; 32 ms */
void dac_start(void);
uint32_t dac_played(void);  /* samples so far; to be asked at least each 30 ms */
void dac_put(uint32_t at, int16_t left, int16_t right);     /* the sample number `at` */
