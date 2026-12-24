/* As beam.h: the only setting picture.c asks for */
#pragma once
#include <stdbool.h>
extern struct settings { bool round; } settings;
static inline bool settings_edge(void) { return false; }
