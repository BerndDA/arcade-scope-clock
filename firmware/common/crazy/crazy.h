/*
 * CRAZY CLOCK, the third clock face: an analog clock that is never left alone. Small orbs slide down its hands, and
 * every few seconds somebody from the games comes by and messes with the time: the hands are pushed, numerals fall,
 * and all of it goes back to the right time (README.md). Portable C, float only, no platform code.
 */
#pragma once

#include "game.h"
#include "scope.h"

/* The built-in acts (acts/, by their names there), one after the other at random; each full hour the parade */
enum { CRAZY_KART, CRAZY_GIANA, CRAZY_MARIO, CRAZY_DRAGON, CRAZY_GHOST, CRAZY_GUARD, CRAZY_SHELL, CRAZY_BANANA, CRAZY_KIWI, CRAZY_PARADE, CRAZY_ACTS };

void crazy_reset(void);                 /* the clock alone, the first act soon */
/* Once a frame, dt at most 0.05 s. Fire: the next act at once; left, right: the one before or after in the list */
void crazy_update(float dt, const struct scope_time *t, struct scope_input in);
void crazy_draw(struct scope_dl *dl, const struct scope_time *t);

void crazy_sounds(bool on);             /* its effects (scope_sfx); off at the start */
bool crazy_sounds_on(void);

void crazy_act(int act);                /* this one now (tests, stills) */
int crazy_now(void);                    /* the act that is on, or -1; from CRAZY_ACTS on those from elsewhere */
int crazy_count(void);                  /* the acts so far: another number, another act has started */
const char *crazy_name(void);           /* the last one's, */
const char *crazy_error(void);          /* and what went wrong with it; "": nothing */

/* Acts from elsewhere, the server's: how many there are; the one it would like now, or -1; and its text, which is
 * needed only for the call (NULL: it can't be had). Every second act is one of them */
void crazy_more(int n);
int crazy_wanted(void);
void crazy_give(const char *name, const char *text, size_t size);
float crazy_off(int hand);              /* how far a hand is from the time, radians: 0 hour, 1 minute, 2 second */
int crazy_away(void);                   /* numerals that aren't in their place */
