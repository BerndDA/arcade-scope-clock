/* Super Mario World's hero as strokes */
#pragma once

#include <stdbool.h>

/* x, y: the middle between his soles, pixels. rides: his legs are hidden. False: a pose there is no drawing for (his
 * sprites are followed instead, as all others') */
bool smw_hero(int pose, float x, float y, bool right, bool big, bool rides);
