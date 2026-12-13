// The ODROID-GO's display: a card the clock sends when its scene changes (the tune, the game, the
// clock face), drawn once. Not a live picture: nothing is drawn while a game is played.
#pragma once
#include <Arduino.h>

// Start the display (dark) and the drawing task (core 1, below the loop's priority)
void screenBegin();
// A card from the clock: the text after the chunk headers, see screen.cpp. Any task.
void screenCard(const char *text, size_t len);
// A card made here (no clock connected yet, a Mac connected): same format
void screenLocal(const char *text);
// Light the backlight again for a while (the Volume button)
void screenWake();
// The battery, for the card's corner
void screenBattery(uint8_t percent);
