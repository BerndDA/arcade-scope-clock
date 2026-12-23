/* The SIDKick pico's pins, the 2350DAC. Not those of the published source (../sidkick-pico/Source/SKpico.c, an older
 * board: there 8 is an output, here it is PHI2). Seen on the chip with src/tryout.c while the clock played @sidtest;
 * the DAC's and what isn't wired in the clock from the code of its own firmware 0.30 */
#pragma once
enum {
	PIN_D0 = 0,                     /* D0-D7 */
	PIN_PHI2 = 8, PIN_RW = 9, PIN_CS = 10,
	PIN_A0 = 14,                    /* A0-A4 */
	PIN_A5 = 19, PIN_A8 = 20, PIN_RES = 22,
	PIN_LED = 26,                   /* WS2812 */
	PIN_DIN = 11, PIN_BCK = 28, PIN_LRCK = 29       /* the DAC */
};
