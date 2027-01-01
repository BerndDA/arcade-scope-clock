/* The USB stick while it is filled (../system/fill.h), on the scope */
#pragma once

#include "fill.h"
#include "scope.h"

void fill_draw(struct scope_dl *dl, const struct fill_view *v, float t);    /* t: seconds */
void fill_line(char *s, int size, const struct fill_view *v);               /* how far it is */
