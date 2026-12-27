/* The effects on or off: kept by itself, as the clock's other variables are gone while another scene is on (its modes share RAM) */
#include "crazy.h"

static bool sounds;
void crazy_sounds(bool on) { sounds = on; }
bool crazy_sounds_on(void) { return sounds; }
