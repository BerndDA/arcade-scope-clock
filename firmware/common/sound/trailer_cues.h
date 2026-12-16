/*
 * The trailer's cues in frames of 20 ms, one list for its picture
 * (../scope/trailer.c) and its sound (sid_driver.c), so they can't drift apart.
 */
#pragma once

enum {
	TC_LEADER = 0,          /* 3, 2, 1: TC_COUNT frames each */
	TC_COUNT = 50,
	TC_CARD = 150,          /* the rating card */
	TC_FALL = 275,          /* an orb falls ... */
	TC_B1 = 310, TC_B2 = 354, TC_B3 = 384, TC_B4 = 404, TC_B5 = 416,   /* ... and bounces; rests from B5 */
	TC_HELLO = 440,         /* it says hello */
	TC_V1 = 500, TC_V2 = 520, TC_V3 = 540,   /* three voices, one after the other */
	TC_SWARM = 620,         /* more and more, gliding */
	TC_LAND = 1050,         /* the chord and the logo, one orb short */
	TC_DOWN = 1180,         /* somebody notices: the chord runs down */
	TC_DOWN_LEN = 34,
	TC_CRICKET1 = 1235, TC_CRICKET2 = 1290,
	TC_COUGH = 1345,
	TC_ENTER = 1395,        /* Giana and the missing orb jump in */
	TC_HOP = 1422,          /* on the first letter; the next every TC_HOP_LEN */
	TC_HOP_LEN = 24,
	TC_KICK = 1530,
	TC_IN = 1572,           /* the orb is in its place */
	TC_CHORD = 1584,
	TC_AROUND = 1650,       /* ALL AROUND YOU */
	TC_FADE = 1790,
	TC_TURN = 1830,         /* IF YOU TURN AROUND */
	TC_BA = 1880, TC_DUM = 1889, TC_TSS = 1903,
	TC_END = 1960,
};
