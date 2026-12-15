/*
 * Frames over Wi-Fi (UDP, port 5004), core 0. A frame comes as packets of whole
 * rings (or lines), each with the frame's header:
 *   "SVU1", u32 frame number, u32 when to show it (ms, the sender's clock),
 *   u16 rings, u16 steps, u16 first ring, u16 rings in this packet,
 *   u16 0: rings, 1: lines, u16 0, f32 x 3 (as over USB), then the rings' bits.
 * The frames wait in a buffer and are shown WIFI_DELAY_MS after the time the fastest
 * packets take, so packets that come late don't disturb the picture. A packet that
 * never comes leaves its rings as they were in the frame before.
 * "SVU?" is answered with "SVU!" (the Mac finds the Pico with a broadcast); while
 * frames come, a line of text with the statistics goes back once a second.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define WIFI_UDP_PORT 5004
#define WIFI_DELAY_MS 150   /* tools/play.js sends this much ahead */

/* Start the chip and connect; no network name: Wi-Fi stays off. Keeps the two pointers */
void wifi_start(const char *ssid, const char *pass);
/* Often, from core 0's loop: the radio, the packets, the next frame to vbeam */
void wifi_poll(void);
/* For the status line: "off", "connecting" or the address */
const char *wifi_state(void);
