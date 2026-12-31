/*
 * WEATHER as a mode: the weather now and the next three days as pictograms (../common/scope/weather.c), from the
 * server (@server, make serve: GET /weather, tools/weather.py), never from the gamepad's card: it would be old there.
 */
#pragma once

#include "mode.h"

extern const struct mode weather_mode;
/* The server's text into w; false: that isn't one, or not whole */
bool weather_read(const char *text, struct scope_weather *w);
