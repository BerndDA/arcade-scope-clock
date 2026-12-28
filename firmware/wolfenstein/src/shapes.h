/* The strokes (simulator/tools/wolfenstein, C++) for the rest of the program, which is C. GPL-2.0, as Intenseflow */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

int shapes(bool level, int max);        /* what the engine shows, by picture_put(): how many, or wolfscreen_shapes()'s -1, -2 */
void shapes_wide(bool scope);           /* for a scope's screen, not the round tube */
bool shapes_is_wide(void);
const int *shapes_most(void);           /* faces, things, covers of the fullest frame */
int shapes_detail(bool next);           /* how far away one sees what is on the walls, 0 to 2 (wolflines.h); next: the next one first */
void shapes_buttons(void);             /* a key for the next weapon: keys.c */

#ifdef __cplusplus
}
#endif
