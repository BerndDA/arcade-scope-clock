/* The picture while the SIDKick gets new firmware (../sound/sidkick.h): the chip, the bytes that go in, how far it is */
#pragma once
#include "scope.h"
#include "sidkick.h"

/* t: seconds, counting on */
void sidkick_draw(struct scope_dl *dl, const struct sidkick_view *v, float t);
void sidkick_line(char *s, int size, const struct sidkick_view *v);     /* how it is, in words */
