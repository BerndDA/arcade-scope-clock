/* The RGB LED (WS2812), sent by the PIO: no interrupt has to wait for it */
#pragma once
#include <stdint.h>

void led_start(void);           /* off */
void led_set(uint32_t rgb);     /* 0xRRGGBB. It keeps it until the next */
