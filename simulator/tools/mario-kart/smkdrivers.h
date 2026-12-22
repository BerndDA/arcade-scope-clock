/*
 * Super Mario Kart's eight drivers as strokes, drawn by hand after the game's sprites: each from behind, from the
 * side (looking right) and from the front. Units: half a pixel of the game's sprite at 1:1; 0, 0 on the ground
 * below the kart's middle, y up. Bytes: SMK_P n x y ... a line through n points; SMK_E cx cy rx ry mask an ellipse
 * (its lit eighths, from the leftmost point clockwise over the top); SMK_D: what follows only when near; 0 the end.
 */
#pragma once

#include <stdint.h>

enum { SMK_END, SMK_P, SMK_E, SMK_D };
enum { SMK_BEHIND, SMK_SIDE, SMK_FRONT };
/* By the game's number for the driver / 2 (RAM: the kart's byte 0x12) */
enum { SMK_MARIO, SMK_LUIGI, SMK_BOWSER, SMK_PEACH, SMK_DK, SMK_KOOPA, SMK_TOAD, SMK_YOSHI };
struct smk_driver { const int8_t *view[3]; int8_t half, top; };   /* half: the head's half width, top: its height */
extern const struct smk_driver smk_drivers[8];

/* In the same strokes: the digits 1 to 8 (0..20 high, 12 wide) and the items by the game's number, around 0, 0:
 * mushroom, feather, star, banana, green shell, red shell, ghost, coin, lightning */
#define SMK_ITEMS 9
extern const int8_t *const smk_digits[9], *const smk_items[SMK_ITEMS];
