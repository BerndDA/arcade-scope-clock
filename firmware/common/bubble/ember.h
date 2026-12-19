#ifndef BUBBLE_EMBER_H
#define BUBBLE_EMBER_H

#include "scope.h"

/* Original player artwork. x/y are the sprite's top left in picture units;
   unit is the size of one C64 pixel. Pose is relative to sprite $60. */
void ember_draw(struct scope_dl *dl, float x, float y, float unit, unsigned pose);

#endif
