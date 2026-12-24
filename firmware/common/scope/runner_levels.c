/*
 * BEAM RUNNER's levels: ASCII maps, 14 rows, any width (up to RUNNER_MAX_W).
 *   = solid   o ring   E walker   ^ spikes   S spring   C checkpoint   P start   F exit
 *   - crumbles once stepped on, and comes back   M, N lift: across (3 tiles each way), up and down (2)
 *   H hopper: leaps after the runner   W moth: flies a sine   U urchin: can't be stomped
 *   Z gate: an arc to the next solid tile above (at most 5 tiles), on and off   L a life
 *   X the boss, as wide as 3 tiles, 8 to each side to leap in; the exit opens when it is beaten
 * After a change: make check (tools/runner_test.c plays every level to its exit).
 */
#include "runner_levels.h"
#include "../sound/sid_driver.h"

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

static const char *const level2[RUNNER_ROWS] = {
	"",
	"",
	"==================================================================================================================================================================",
	"==================================================================================================================================================================",
	"                                                            ==                                                          ============",
	"                                                            ==                                                          ============",
	"                                                                                                                        ============     L",
	"                                                                                        o                               ============        ooo",
	"                                                      oo                                o                               ============        ===",
	"                             oo                      ====                              ---             o     o     o",
	"                                     o o o o                                      ---       ---                           o  o",
	"  P   o o o            H     ^^                    E         E       C                                   H       H              E        S           ^^        F",
	"====================================----------===================================                =================================================================",
	"====================================          ===================================                =================================================================",
};

static const char *const level3[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"                                                                             o o",
	"                                                      o                                                                                 L",
	"                                               o                C                  W   o o                                             ooo",
	"                                                            ============      M                                       W                ===",
	"                o  o  o           W                   N     ============",
	"                                                                                        M                        oo   oo   oo",
	"  P   o o           M         o         o      N                                                     E    E                         S            H     F",
	"=============              ================                =                                    ==============   --   --   --   ==========================",
	"=============              ================                =                                    ==============                  ==========================",
};

static const char *const level4[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"",
	"                                                                                           oooo",
	"                                                                                           ====",
	"                                                     o o    o o                                                 oo             o    o",
	"                oo     ooo                           ===    ===",
	"                                                                                                                              ---  ---",
	"  P   o o       ^^     ^^^          U       E       ^^^^^^^^^^^^^^        C          S  ^^^^^^^^           U    ^^    U       ^^^^^^^^^^        H   U       ^^     F",
	"======================================================================================================================================================================",
	"======================================================================================================================================================================",
};

static const char *const level5[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"",
	"                                                                                             o   o   o",
	"                                                                                 H     o                                          o     o",
	"                                                                              ============= --- --- --- ===",
	"                              o   o   o                                       =============             ===         o                   M",
	"                                                                          N   =============             ===",
	"  P   o o          Z     o          E           U     Z        C              =============             ===      Z     Z          M               E  ^^  F",
	"==============================  ==  ==  =================================    =============                  =================                ===============",
	"==============================  ==  ==  =================================    =============                  =================                ===============",
};

static const char *const level6[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"",
	"                                                                                                             ooLoo",
	"                                                                                          W                  =====",
	"                                         W                                            o       o",
	"                     oo                                                                                                                        oo   oo",
	"                                    o   o   o                                                 M",
	"  P   o o         Z      Z                            H     U    ^^    C              M                 S  ^^^^^^^^          Z    H   Z                        U    E  F",
	"==================================--------------=================================                    =======================================   --   --   =================",
	"==================================              =================================                    =======================================             =================",
};

static const char *const level7[RUNNER_ROWS] = {
	"",
	"",
	"",
	"",
	"",
	"",
	"",
	"",
	"                                    o      o",
	"                       oo          o oo   o o                            L      o   o              o   o",
	"",
	"  P   o o        H     ^^   E                       U       Z        C                       X                   F",
	"================================   ----   ---=============================================================================",
	"================================             =============================================================================",
};

const struct runner_level runner_levels[] = {
	{ "FIRST LIGHT", level0, SD_TUNE_THEME, RUNNER_SUNRISE },
	{ "PHOSPHOR PEAKS", level1, SD_TUNE_THEME, RUNNER_PEAKS },
	{ "GROUND LOOP", level2, SD_TUNE_CAVE, RUNNER_CAVE },
	{ "SINE SEA", level3, SD_TUNE_SEA, RUNNER_SEA },
	{ "SPIKE TRAIN", level4, SD_TUNE_THEME, RUNNER_CITY },
	{ "RASTER RUINS", level5, SD_TUNE_CAVE, RUNNER_RUINS },
	{ "HIGH VOLTAGE", level6, SD_TUNE_SEA, RUNNER_WIRES },
	{ "THE BIG NOISE", level7, SD_TUNE_BOSS, RUNNER_RIPPLES },
};
const int runner_level_count = sizeof runner_levels / sizeof runner_levels[0];
