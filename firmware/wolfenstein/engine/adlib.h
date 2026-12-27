/* An AdLib's sound chip (YM3812), light enough for the Pico: adlib.cpp. GPL-2.0, as Intenseflow */
#pragma once

#include <stdint.h>

void adlib_reset(float hz);                     /* the samples a second */
void adlib_write(uint8_t reg, uint8_t val);
void adlib_mix(float *out, int n);              /* adds n samples; 1: one voice at its loudest */
