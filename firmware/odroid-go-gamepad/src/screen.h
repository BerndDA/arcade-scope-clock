// The ODROID-GO's display: a card the clock sends when its scene changes (the tune, the game, the
// clock face), drawn once. Not a live picture: nothing is drawn while a game is played.
#pragma once
#include <Arduino.h>

// Start the display (dark) and the drawing task (core 1, below the loop's priority)
void screenBegin();
// A card from the clock (its text, maybe a picture after it; see screen.cpp), chunk headers
// taken off. Any task; copied.
void screenCard(const uint8_t *data, size_t len);
constexpr size_t SCREEN_CARD_MAX = 1024 + 3 + 10 * 2048;
// A card made here (no clock connected yet, a Mac connected): same format
void screenLocal(const char *text);
// Light the backlight again for a while (the Volume button)
void screenWake();
// The battery, for the card's corner
void screenBattery(uint8_t percent);
