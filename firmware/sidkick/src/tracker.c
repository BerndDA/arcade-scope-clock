/* tracker.h. The cores share only flags, each written by one of them: `stop` and `plays` say whose the song is */
#include "tracker.h"

#include <math.h>
#include <string.h>

#include "song.h"

#ifdef PICO_ON_DEVICE
#include "hardware/sync.h"
#define BARRIER() __dmb()
#else
#define BARRIER() __sync_synchronize()
#endif

#define MOST 32
#define LOUD 0.5f               /* as on the clock (mod_tunes.c): two channels at their loudest fill it; what is louder turns the song down */
#define GLIDE (1.0f / 256)      /* a sample, when it pauses, goes on or stops: no clicks */

static uint8_t room[TRACKER_ROOM] __attribute__((aligned(4)));
static struct song song;        /* core 1's while plays */
static volatile bool plays, stop, paused;
static uint32_t length;         /* samples */
static float loud, gain;
static volatile bool over;
/* core 0 asks for the picture, core 1 makes it between two steps */
static volatile bool look, looked;
static struct told told;

/* ---- core 0 */
void tracker_stop(void) { stop = true; }
bool tracker_silent(void) { if (!plays) look = looked = false; return !plays; }
uint8_t *tracker_room(void) { return room; }
void tracker_pause(bool on) { paused = on; }

bool tracker_begin(size_t size)
{
	if (plays || size > sizeof room || !song_load(&song, room, size, TRACKER_RATE)) return false;
	length = song_length(&song);
	loud = LOUD;
	gain = 0.0f;
	over = false;
	memset(&told, 0, sizeof told);
	memcpy(told.title, song_title(&song), sizeof told.title - 1);
	told.s.length = (int)(length / TRACKER_RATE) + TOLD_FADE;
	stop = false;
	BARRIER();
	plays = true;
	return true;
}

uint32_t tracker_tells(uint8_t *out)
{
	if (!plays) return 0;
	if (!looked) { look = true; return 0; }
	BARRIER();
	const uint32_t n = told_pack(out, &told);
	BARRIER();
	looked = false;
	return n;
}

/* ---- core 1 */
bool tracker_on(void) { return plays; }

static void picture(void)
{
	told.state = over ? TOLD_ENDED : paused ? TOLD_WAITS : TOLD_PLAYS;
	told.s.seconds = (int)(song_played(&song) / TRACKER_RATE);
	song_picture(&song, &told.s);
}

void tracker_samples(int16_t *s, int n)
{
	float buf[MOST];

	BARRIER();
	memset(s, 0, (size_t)n * 2 * sizeof *s);
	if (look && !looked) {
		picture();
		BARRIER();
		look = false;
		looked = true;
	}
	const bool rests = stop || paused || over;
	if (rests && gain == 0.0f) {
		BARRIER();
		if (stop) plays = false;
		return;
	}
	song_run(&song, buf, n);
	const uint32_t played = song_played(&song);
	float fade = 1.0f;
	if (played > length) {
		fade = 1.0f - (float)(played - length) / (float)(TOLD_FADE * TRACKER_RATE);
		if (fade <= 0.0f) { fade = 0.0f; over = true; }
	}
	const float to = rests ? 0.0f : 1.0f;
	for (int i = 0; i < n; i++) {
		gain = gain < to ? fminf(gain + GLIDE, to) : fmaxf(gain - GLIDE, to);
		const float a = fabsf(buf[i]);
		if (a * loud > 1.0f) loud = 1.0f / a;   /* never up again: the song keeps its louder and quieter parts */
		s[2 * i] = s[2 * i + 1] = (int16_t)lroundf(buf[i] * loud * fade * gain * 32767.0f);
	}
}
