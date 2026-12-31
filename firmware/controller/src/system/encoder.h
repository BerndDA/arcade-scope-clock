/*
 * The rotary encoder with its push switch on J2 (GP10 CLK/A, GP11 DT/B, GP12 SW; closed = low, 10k and 10 nF
 * on the board). For the menu and the volume (main.c): the games don't get it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PIN_ENC_A  10
#define PIN_ENC_B  11
#define PIN_ENC_SW 12
#define ENCODER_HOLD_MS 600   /* held this long: ENCODER_HOLD, at once; let go before: ENCODER_PUSH */

enum encoder_event { ENCODER_NONE, ENCODER_PUSH, ENCODER_HOLD };

/* On the core that calls it: its interrupt follows the turning. After timesync_init() */
void encoder_init(void);
/* The clicks since the last call, > 0 clockwise */
int encoder_turned(void);
/* The switch; every 20 ms, which also outlasts its bouncing */
enum encoder_event encoder_button(uint32_t now_ms);
