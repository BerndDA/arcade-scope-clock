/*
 * Calibrating the circle generator (@cal): every shape's size against the
 * positions (the sine's real amplitude), the circles' Y/X (the cosine filter
 * against the sine filter), the blanking's phase and the settle time (dark
 * after each change of the DACs), kept in the settings. Its picture, drawn
 * instead of the test pattern, shows all four, and the phase between the
 * filters (thin lines at ±45 degrees).
 */
#pragma once

#include <stdbool.h>

#include "scope.h"
#include "stream.h"

#define CAL_MAX 200   /* SIZE and Y/X: ±20 %, in 0.1 % */

/* The stream's configuration with the calibration in the settings */
void calib_cfg(struct stream_cfg *cfg);

/* The calibration picture */
void calib_draw(struct scope_dl *dl);

/* An arrow key ('A' up .. 'D' left): up/down choose the value, left/right
 * change it a step (SIZE, Y/X 0.1 %; PHASE, SETTLE 0.5 us); true if a value
 * changed (to store) */
bool calib_arrow(int c);

/* The values, on the console */
void calib_print(void);
