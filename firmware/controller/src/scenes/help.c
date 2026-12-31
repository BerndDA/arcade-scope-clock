/* The setup pages' own menus, see help.h. A line: at most some 36 characters, in the font's letters (test/menu_test.c) */
#include "help.h"

#include <stddef.h>

#include "app.h"

/* RESET takes two presses: the values are the result of an evening at the scope */
static enum { NO, SURE, DONE } reset;
static void cal_opened(void) { reset = NO; }
static const char *cal_value(int i) { (void)i; return reset == NO ? "" : reset == SURE ? "SURE? AGAIN" : "DONE"; }
static void cal_change(int i, int dir)
{
	(void)i;
	if (dir < 0 || reset == DONE) {
		reset = NO;
		return;
	}
	if (reset == SURE) app_cal_reset();
	reset = reset == NO ? SURE : DONE;
}
static const char *const cal_labels[] = {"RESET"};
static const char *const cal_help[] = {
	"SIZE: THE SQUARE'S CORNERS MEET",
	"Y/X: CIRCLE TOUCHES THE SQUARE",
	"PHASE: ARCS FROM TICK TO TICK",
	"SETTLE: SMALL, BUT NO STREAKS",
	"RV1, RV2: THIN DIAGONALS",
	"UP/DOWN: WHICH   L/R: CHANGE", NULL};
const struct menu_app help_cal = {.title = "CALIBRATE", .n = 1, .labels = cal_labels, .value = cal_value, .change = cal_change, .opened = cal_opened, .help = cal_help, .press = true};

static const char *const letters_help[] = {
	"LEFT HALF: AS BEFORE",
	"RIGHT HALF: SHORT STROKES THINNER",
	"L/R: HOW MUCH THINNER",
	"UP/DOWN: A LONGER LIST, FLICKER", NULL};
const struct menu_app help_letters = {.title = "LETTERS", .help = letters_help};

static const char *const strokes_help[] = {
	"OFF: EVERY STROKE A WHOLE ORBIT",
	"THIN: AS TEXT IS DRAWN NOW",
	"WINDOW: LIT NEAR THE MIDDLE ONLY",
	"L/R: THE WINDOW'S STEPS",
	"UP/DOWN: ITS BRIGHTNESS", NULL};
const struct menu_app help_strokes = {.title = "STROKES", .help = strokes_help};

static const char *const tilted_help[] = {
	"THE ELLIPSES SHOULD CLOSE",
	"RIGHT: WAITS FOR THE FILTER",
	"LEFT: DOESN'T, STARTS ARE SKEWED",
	"UP: TURNING   DOWN: STANDING", NULL};
const struct menu_app help_tilted = {.title = "TILT", .help = tilted_help};

static const char *const spirals_help[] = {
	"NO STEPS WHERE QUARTERS MEET",
	"L/R: THE DAC EARLIER OR LATER",
	"UP/DOWN: THE TURNS", NULL};
const struct menu_app help_spirals = {.title = "SPIRAL", .help = spirals_help};
