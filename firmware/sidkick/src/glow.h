/* The RGB LED's colour for the music: calm, unlike the SID firmware's. It wanders through the four colours of the
 * SNES' buttons, and swells with the sound over about a second instead of flashing with each note. No hardware here
 * (test/glow.c); the LED: led.c */
#pragma once
#include <stdint.h>

#define GLOW_HZ 200             /* so often it is asked: fast enough to mix the steps between two of the LED's values */
#define GLOW_MAX 40             /* of 255: the brightest */

struct glow {
	float level, most;          /* how loud, smoothed; the loudest lately: a quiet song glows, too */
	float at;                   /* which colour, 0 to 4 */
	float rest[3];
};
/* How far a sample is from where the sound rests, for the loudest: at rest the SID puts out a constant, 179 to 293, that nobody hears.
 * rest: 0 to begin with; it follows within 0.1 s, at 44,100 samples a second */
static inline int glow_from_rest(int32_t *rest, int sample)
{
	*rest += (sample * 256 - *rest) / 4096;
	const int d = sample - *rest / 256;
	return d < 0 ? -d : d;
}
/* The loudest of these since the last time. Returns red, green, blue: 0xRRGGBB */
uint32_t glow_next(struct glow *g, int loudest);
