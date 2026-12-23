/*
 * COMICS as a mode: the shared picture code (../common/scope/comic.c) with the pack in the flash (make comics), or with
 * a server (@server, make serve) the comics from there, one by one.
 */
#pragma once

#include "mode.h"

extern const struct mode comics_mode;
void comics_flash(void);   /* the pack in the flash, or none: at the start and after an upload */
