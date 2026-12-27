/* An act: a Lua script (README.md), with a fixed piece of memory, a limit on its steps and nothing in reach but the
 * clock. One at a time; whatever goes wrong ends it, and script_error() says why. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "scope.h"

bool script_start(const char *name, const char *text, size_t size);   /* the text is needed only now */
bool script_update(float dt);           /* false: it is over */
void script_draw(struct scope_dl *dl);
void script_end(void);
const char *script_name(void);          /* the last one's, */
const char *script_error(void);         /* and its error, "": none; until the next starts */
/* What it cost so far: the most steps of the virtual machine in a frame, the most memory */
void script_cost(int *steps, int *bytes);
int script_stack(void);                 /* bytes of its stack ever used, on the Pico */

/* acts/, in acts.c (tools/acts.py) */
struct crazy_script { const char *name, *text; size_t size; };
extern const struct crazy_script crazy_acts[];
