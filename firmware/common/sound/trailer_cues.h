/*
 * The trailer's cues in frames of 20 ms, one list for its picture
 * (../scope/trailer.c) and its sound (sid_driver.c), so they can't drift apart.
 */
#pragma once

#include <math.h>

enum {
	/* The splash, ORBY ATMOS 2Z: a beat of 25 frames from the lock on */
	TC_SPLASH = 0,          /* dark; a point of light falls */
	TC_DROP = 42,           /* it touches: ripples; then it circles around us */
	TC_SWING = 122,         /* the title unfolds from it and swings in */
	TC_LOCK = 184,          /* it is face-on (and overshoots): the chord */
	TC_STILL = 203,         /* it stands, and starts to swell */
	TC_2Z = 209,            /* 2Z pops in: the first ping */
	TC_PEAK = 226,          /* the title at its brightest */
	TC_2Z_PEAK = 234,       /* 2Z at its brightest: the second ping */

	TC_LEADER = 264,        /* 3, 2, 1: TC_COUNT frames each */
	TC_COUNT = 50,
	TC_CARD = TC_LEADER + 150,          /* the rating card */
	TC_FALL = TC_LEADER + 275,          /* an orb falls ... */
	TC_B1 = TC_LEADER + 310, TC_B2 = TC_LEADER + 354, TC_B3 = TC_LEADER + 384, TC_B4 = TC_LEADER + 404, TC_B5 = TC_LEADER + 416,   /* ... and bounces; rests from B5 */
	TC_HELLO = TC_LEADER + 440,         /* it says hello */
	TC_V1 = TC_LEADER + 500, TC_V2 = TC_LEADER + 520, TC_V3 = TC_LEADER + 540,   /* three voices, one after the other */
	TC_SWARM = TC_LEADER + 620,         /* more and more, gliding */
	TC_LAND = TC_LEADER + 1050,         /* the chord and the logo, one orb short */
	TC_DOWN = TC_LEADER + 1180,         /* somebody notices: the chord runs down */
	TC_DOWN_LEN = 34,
	TC_CRICKET1 = TC_LEADER + 1235, TC_CRICKET2 = TC_LEADER + 1290,
	TC_COUGH = TC_LEADER + 1345,
	TC_ENTER = TC_LEADER + 1395,        /* Giana and the missing orb jump in */
	TC_HOP = TC_LEADER + 1422,          /* on the first letter; the next every TC_HOP_LEN */
	TC_HOP_LEN = 24,
	TC_KICK = TC_LEADER + 1530,
	TC_IN = TC_LEADER + 1572,           /* the orb is in its place */
	TC_CHORD = TC_LEADER + 1584,
	TC_AROUND = TC_LEADER + 1650,       /* ALL AROUND YOU */
	TC_FADE = TC_LEADER + 1790,
	TC_TURN = TC_LEADER + 1830,         /* IF YOU TURN AROUND */
	TC_BA = TC_LEADER + 1880, TC_DUM = TC_LEADER + 1889, TC_TSS = TC_LEADER + 1903,
	TC_END = TC_LEADER + 1960,
};

/* The splash's orb on its way around us, f frames after TC_DROP: its angle,
 * 0 at the right, PI/2 farthest away, 3 PI/2 nearest; faster and faster. The
 * sound opens when it comes near. */
static inline float tc_orb_angle(float f)
{
	return 4.71238898f + 6.28318531f * 2.4f * powf((f < 0.0f ? 0.0f : f) / (float)(TC_SWING - TC_DROP), 1.5f);
}
