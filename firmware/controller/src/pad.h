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

/* A card for the pad's screen (firmware/odroid-go-gamepad/src/screen.cpp has
 * the format): begin, the lines, send. Each line is a tag and its text:
 *   K header   T title   S subtitle   L label\tvalue   X paragraph   H hint
 * UTF-8. The card goes out at once if a pad with a screen is connected, or
 * when one connects; the same card twice is sent once. Main loop only. */
#define PAD_CARD_MAX 1024
void pad_card_begin(void);
void pad_card_line(char tag, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void pad_card_send(void);
