/*
 * A Bluetooth LE MIDI instrument, "SID bridge": what a Mac, a phone or a
 * tablet plays on it comes out of midi_bt_next(), each message at its time.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Takes a second or two (the radio's firmware); false: no radio */
bool midi_bt_init(void);
/* The next message that is due; false: none now */
bool midi_bt_next(uint32_t now, uint8_t *status, uint8_t *d1, uint8_t *d2);
/* Somebody is connected */
bool midi_bt_connected(void);
/* Messages since the start, and how many found the queue full */
void midi_bt_stats(uint32_t *messages, uint32_t *lost);
