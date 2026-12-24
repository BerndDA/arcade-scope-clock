/* BEAM RUNNER's levels (runner_levels.c) */
#pragma once

#define RUNNER_ROWS 14
#define RUNNER_MAX_W 200

/* What is far behind it, faint (runner.c, draw_scenery); the sea has water in its pits, too */
enum { RUNNER_PLAIN, RUNNER_SUNRISE, RUNNER_PEAKS, RUNNER_CAVE, RUNNER_SEA, RUNNER_CITY, RUNNER_RUINS, RUNNER_WIRES, RUNNER_RIPPLES };

struct runner_level {
	const char *name;
	const char *const *map;   /* RUNNER_ROWS rows, top first; short rows end in air */
	unsigned char tune;       /* SD_TUNE_* (../sound/sid_driver.h) */
	unsigned char scenery;    /* RUNNER_PLAIN, ... */
};

extern const struct runner_level runner_levels[];
extern const int runner_level_count;
