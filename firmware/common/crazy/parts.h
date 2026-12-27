/* The clock's parts as the acts get at them (crazy.c; script.c hands them to Lua). Hands: 0 hour, 1 minute, 2 second;
 * angles clockwise from 12 o'clock, radians; places around the dial's middle, y up; numerals 0 (the 12) to 11 */
#pragma once

#include "game.h"
#include "scope.h"

#define CZ_R 0.80f              /* the dial, and room for visitors on it and beside it */
#define CZ_CY (-0.10f)          /* its middle on the picture */
#define CZ_G 1.7f
#define CZ_ORBS 6
enum { CZ_HOME, CZ_LOOSE, CZ_HELD };
enum { CZ_BURST, CZ_RING };

const struct scope_time *cz_time(void);
float cz_angle(int h);                  /* as it is seen, */
float cz_true(int h);                   /* and where it belongs */
float cz_length(int h);
void cz_push(int h, float off);         /* held off its time by so much, until it is released; it gets there softly, */
void cz_set(int h, float off);          /* or at once */
void cz_release(int h, float v);        /* back by its spring, starting with v rad/s */
void cz_stretch(int h, float k);        /* k times as long */
void cz_home(int i, float *x, float *y);
int cz_num(int i, float *x, float *y);  /* where it is: CZ_HOME ... */
void cz_loosen(int i, float vx, float vy);              /* it falls, and is back a few seconds later */
void cz_carry(int i, float x, float y);                 /* held there, until it is loosened */
int cz_knock(float x, float y, float reach, float vx, float vy);   /* whoever is near falls; the numerals among them */
void cz_shake(float vx, float vy);      /* a blow to the dial, */
void cz_lean(float ax, float ay);       /* a push without throwing off the orbs */
void cz_shaken(float *x, float *y);     /* how far it is from its place */
void cz_effect(int kind, float x, float y, float r, float life);
void cz_sound(int e);
bool cz_bounce(float *x, float *y, float *vx, float *vy, float r, float bounce);   /* kept inside radius r. True: it touched */
bool cz_orb(int i, float *x, float *y);
void cz_orb_gone(int i);
bool cz_orb_new(float x, float y, float vx, float vy);
