/*
 * The Pico 2 W's LED (on the Wi-Fi chip) shows the state, most urgent first:
 *   one short flash every 2 s   time unknown, no Wi-Fi network stored (@wifi)
 *   fast blink (4 Hz)           time unknown, connecting to Wi-Fi / asking NTP
 *   two short flashes every 2 s time known, the pad isn't connected
 *   on                          time known, pad connected; off for a moment
 *                               on each pad button
 */
#pragma once

#include <stdbool.h>

/* Call every frame; nothing if the Wi-Fi chip didn't start */
void led_poll(bool time_known, bool network_stored, bool pad_connected, bool pad_pressed);
