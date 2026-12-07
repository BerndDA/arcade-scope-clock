/* BEAM RUNNER's levels (runner_levels.c) */
#pragma once

#define RUNNER_ROWS 14
#define RUNNER_MAX_W 160

struct runner_level {
	const char *name;
	const char *const *map;   /* RUNNER_ROWS rows, top first; short rows end in air */
};

extern const struct runner_level runner_levels[];
extern const int runner_level_count;
