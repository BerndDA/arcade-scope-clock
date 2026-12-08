/*
 * The ODROID-GO gamepad (firmware/odroid-go-gamepad) over Bluetooth LE:
 * HID over GATT with BTstack, on the Pico 2 W's radio next to Wi-Fi.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Buttons in the pad's report (firmware/odroid-go-gamepad) */
enum {
	PAD_A = 0x01, PAD_B = 0x02, PAD_SELECT = 0x04, PAD_START = 0x08, PAD_MENU = 0x10, PAD_VOLUME = 0x20,
};

struct pad_state {
	bool connected;
	bool left, right, up, down;
	uint8_t buttons;
};

/* After timesync_init() (it starts the radio chip) */
void pad_init(void);
/* Main loop: prints what happened in the background */
void pad_poll(void);
struct pad_state pad_get(void);
void pad_set_log(bool on);
/* Forget the stored pad (and its pairing) and search again */
void pad_forget(void);
