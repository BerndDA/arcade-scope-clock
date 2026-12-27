/* The gamepad as Wolfenstein's keys: keys.c. GPL-2.0, as Intenseflow */
#pragma once

#include <stdbool.h>

void keys_poll(bool level);             /* level: one is being played or shown, no menu */
bool keys_run(void);
