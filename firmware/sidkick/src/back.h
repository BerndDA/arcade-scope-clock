/* The way back to the clock: a wire from A8/IO to its GP1, by UART1. Driven only while the clock's PHI2 runs: without
 * power it must get none from us */
#pragma once
#include <stdbool.h>

#include "sback.h"

bool back_phi2(void);
/* Again and again: switches the pin on and off with the clock. True: a packet may be sent */
bool back_ready(void);
/* The same at another speed than SBACK_BAUD, which back_ready goes back to; for the DMA: it waits only if the speed changes */
bool back_at(uint32_t baud);
void back_send(const struct sback *s);
/* Any bytes, and waits for them; not without the clock */
void back_bytes(const uint8_t *b, uint32_t n);
void back_off(void);
