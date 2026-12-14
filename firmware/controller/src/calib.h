/*
 * Calibrating the circle generator (@cal): the circles' Y/X amplitude (the
 * cosine filter against the sine filter) and the blanking's phase, kept in
 * the settings. Its picture, drawn instead of the test pattern, shows both,
 * and the phase between the filters (a thin line at 45 degrees).
 */
#pragma once

#include <stdbool.h>

#include "scope.h"
#include "stream.h"

#define CAL_YX_MAX 200      /* ±20 %, in 0.1 % */

/* The stream's configuration with the calibration in the settings */
void calib_cfg(struct stream_cfg *cfg);

/* The calibration picture */
void calib_draw(struct scope_dl *dl);

/* An arrow key ('A' up .. 'D' left): up/down change Y/X by 0.1 %,
 * right/left the phase by a step; true if it changed */
bool calib_arrow(int c);

/* The values, on the console */
void calib_print(void);
