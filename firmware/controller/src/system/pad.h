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
/* Off and on again (VIDEO needs the whole radio): disconnect and search no more; then connect anew */
void pad_sleep(bool on);

#ifdef PAD_FILES
/* The files on the pad's SD card (firmware/odroid-go-gamepad/src/files.cpp): asked, with the Wi-Fi's login (it only
 * goes out encrypted, ../../../common/pad/padlink.h), the pad joins the network, 2 to 5 s, and serves them at its address
 * (the four bytes in the order of lwIP) for a while. Who uses them: files.h */
enum pad_files { PAD_FILES_NONE, PAD_FILES_IDLE, PAD_FILES_ASKED, PAD_FILES_SERVES, PAD_FILES_NO_CARD, PAD_FILES_CANT };   /* NONE: no pad, or one without */
void pad_files_ask(const char *ssid, const char *pass);
enum pad_files pad_files(uint32_t *ip);      /* the last answer; ip may be NULL */
#endif

/* A card for the pad's screen (firmware/odroid-go-gamepad/src/screen.cpp has
 * the format): begin, the lines, send. Each line is a tag and its text:
 *   K header   T title   S subtitle   L label\tvalue   X paragraph   H hint
 * UTF-8. The card goes out at once if a pad with a screen is connected, or
 * when one connects; the same card twice is sent once. Main loop only. */
#define PAD_CARD_MAX 1024
void pad_card_begin(void);
void pad_card_line(char tag, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void pad_card_send(void);
/* The menu's card instead of pad_card_send: it goes out over the scene's at
 * once, without a picture (the same twice is sent once). Until
 * pad_overlay_end the scene's cards wait, then the latest goes out again. */
void pad_overlay_send(void);
void pad_overlay_end(void);

/* The scene's picture on the card, a snapshot of one frame: ask for it ms
 * from now (0: this frame); until it is taken the card waits, so its text
 * and picture come together. The main loop takes it after drawing:
 * if (pad_picture_due()) pad_picture_take(dl). A card without a picture
 * (the clock faces: the time would stand still): pad_picture_none(). */
struct scope_dl;
void pad_picture_later(uint32_t ms);
void pad_picture_none(void);
bool pad_picture_due(void);
void pad_picture_take(const struct scope_dl *dl);
