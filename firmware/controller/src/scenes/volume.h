/*
 * The volume by the encoder (main.c: turned while the menu is closed), and its bar at the bottom of the picture for a
 * moment. Kept with the scene and the station (notes.h). Only with a SIDKick (sid_bus.h); without one nothing happens.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "scope.h"

void volume_turn(int clicks, uint32_t now_ms);
bool volume_shown(uint32_t now_ms);       /* the bar is up */
void volume_draw(struct scope_dl *dl);
