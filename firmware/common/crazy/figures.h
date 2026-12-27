/* Who comes to the clock: the games' own drawings, each at a place on the picture, feet at x, y */
#pragma once

#include "scope.h"

/* pose: smwhero.c's; about 29 units high */
void fig_hero(struct scope_dl *dl, float x, float y, float unit, bool right, int pose);
/* A kart from the side, a driver of smkdrivers.h in it; about 62 units high, 74 long */
void fig_kart(struct scope_dl *dl, float x, float y, float unit, bool right, int driver, float wheels);
/* An item of smkdrivers.h around x, y; about 12 units to each side */
void fig_item(struct scope_dl *dl, float x, float y, float unit, bool right, int item);
/* BUBBLE BOBBLE's dragon, 21 units high */
void fig_ember(struct scope_dl *dl, float x, float y, float unit, bool right, bool blows, float walk);
void fig_kiwi(struct scope_dl *dl, float x, float y, float r, float turn);
/* BEAM RUNNER's walker: spikes all round; look: where to, -1..1 */
void fig_rock(struct scope_dl *dl, float x, float y, float r, float turn, float look);
