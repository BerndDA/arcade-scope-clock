#pragma once

#include "stream.h"

/* Show a test list, record GP2..GP19 with PIO1 and compare; prints the result.
 * Core 0; the caller draws nothing meanwhile. */
void selfcheck_run(const struct stream_cfg *cfg);
