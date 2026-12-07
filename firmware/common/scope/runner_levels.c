/*
 * BEAM RUNNER's levels: ASCII maps, 14 rows, any width (up to RUNNER_MAX_W).
 *   = solid   o ring   E walker   ^ spikes   S spring   C checkpoint   P start   F exit
 */
#include "runner_levels.h"

static const char *const level0[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"                                                       o o o           o o o o",
	"                                                      ======          =========",
	"",
	"             o o                           o                                                o",
	"            =====  o               oo     o o   ======          o",
	"                                   ==                                                    ==",
	"  P   o o o             ^^   E ==  ==                    E         S       C     E    E====         E     F",
	"==================   ====================    ==================   =========================   ==================",
	"==================   ====================    ==================   =========================   ==================",
};

static const char *const level1[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"",
	"                                   oo                                           oo",
	"                      oo          ====                                                                     o",
	"                     ====     E           oo                  oo                ==                               F",
	"               oo           ====         ====                ====               ==                      ==   ========",
	"              ====                                                              ==           o        ====   ========",
	"  P  o o                                          C   E  ^^    E               S==        E     E   ======   ========",
	"===========                                     =======================    ==========================================",
	"===========                                     =======================    ==========================================",
};

const struct runner_level runner_levels[] = {
	{ "FIRST LIGHT", level0 },
	{ "PHOSPHOR PEAKS", level1 },
};
const int runner_level_count = sizeof runner_levels / sizeof runner_levels[0];
