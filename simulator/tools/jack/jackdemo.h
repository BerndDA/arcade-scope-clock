/*
 * The demo: the whole game played by itself, from the intro to its end. No more than the keys held at each of the engine's frames
 * (jackdemo_keys.inc, by make demo from demo.way) and always as much time a frame; as chance is ours, too, it goes the
 * same way on the Mac and on the clock, whatever the camera. GPL-2.0-or-later, as FITD.
 */
#pragma once

#define JACKDEMO_TICKS 4                        /* of the game's 60 a second: about what the clock takes for a frame */

#ifdef __cplusplus
void jackdemo_start(void);                      /* before the game */
bool jackdemo_on(void);
/* A frame's end: ticks until the next; with the demo its keys instead of those pressed, and its own ticks */
unsigned jackdemo_frame(unsigned ticks);
extern "C"
#endif
int jack_rand(void);                            /* the engine's rand() */
