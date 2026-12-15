/*
 * MIDI over Bluetooth LE (the MMA's/Apple's BLE-MIDI): packets to channel
 * messages, each with the time it is due.
 *
 * A packet comes when the radio has its turn, every 10-30 ms, but each
 * message carries the sender's clock (ms, 13 bits). The fastest packets show
 * how that clock lies to ours; a message is due MB_JITTER_US after that. So
 * they are played at the distances the sender meant, unless one comes later
 * still. Plain C.
 */
#pragma once

#include <stdint.h>

#define MB_JITTER_US 30000

void mb_reset(void);
/* Messages that came after their time, since the start; how late the worst was (us) */
extern uint32_t mb_late, mb_late_max;
/* out: in order; due never goes backwards */
void mb_packet(const uint8_t *p, int len, uint32_t now_us,
	       void (*out)(uint32_t due_us, uint8_t status, uint8_t d1, uint8_t d2));
