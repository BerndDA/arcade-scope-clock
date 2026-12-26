/*
 * What the clock and its gamepad (../../odroid-go-gamepad) say to each other about files: the clock lends the pad its
 * Wi-Fi login over Bluetooth, the pad joins the home network with it and serves the files on its SD card as
 * controller/tools/serve.py does, then says where. The login is in the pad's RAM only, until its Wi-Fi goes off again.
 *
 * Bluetooth's "Just Works" pairing doesn't say who is at the other end: anything could call itself "Scope Clock Pad" and
 * be given the login, or name an address of its own with programs for the clock's flash. So both sides have a key, made
 * once on the Mac that builds them (key.py: build/pad/pad_key.h, never in the repo), and what they say is encrypted
 * (the login) and signed (both) with it: HMAC-SHA256, the keystream from it too, a fresh random nonce each time.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Its characteristic in the card's service (5c0c1a00-...): 5c0c1a02-7d1e-4b8a-9f3e-0d6a5c0c1a00, write and notify */
#define PADLINK_NONCE 16
#define PADLINK_TAG 16
#define PADLINK_SSID 33
#define PADLINK_PASS 65
#define PADLINK_ASK (1 + PADLINK_NONCE + PADLINK_SSID + PADLINK_PASS + PADLINK_TAG)      /* clock to pad: 131 bytes */
#define PADLINK_SAY (PADLINK_NONCE + 1 + 4 + 2 + PADLINK_TAG)                            /* pad to clock: 39 bytes */
#define PADLINK_PORT 8766

enum padlink_state { PADLINK_JOINS = 'J', PADLINK_SERVES = 'S', PADLINK_NO_CARD = 'C', PADLINK_NO_WIFI = 'N' };

void padlink_hmac(const void *text, size_t n, uint8_t out[32]);          /* with the key */

/* The clock: nonce is random, new for each */
void padlink_ask(uint8_t msg[PADLINK_ASK], const uint8_t nonce[PADLINK_NONCE], const char *ssid, const char *pass);
/* The pad: false: not from our clock */
bool padlink_asked(const uint8_t *msg, size_t n, uint8_t nonce[PADLINK_NONCE], char ssid[PADLINK_SSID], char pass[PADLINK_PASS]);
/* The pad's answer to the question with this nonce; ip as its four bytes */
void padlink_say(uint8_t msg[PADLINK_SAY], const uint8_t nonce[PADLINK_NONCE], enum padlink_state s, const uint8_t ip[4], uint16_t port);
/* The clock: false: not our pad, or an answer to another question */
bool padlink_said(const uint8_t *msg, size_t n, const uint8_t nonce[PADLINK_NONCE], enum padlink_state *s, uint8_t ip[4], uint16_t *port);

#ifdef __cplusplus
}
#endif
