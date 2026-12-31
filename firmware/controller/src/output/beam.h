/*
 * The circle generator's signals: two PIO state machines fed by DMA, refilled
 * on core 1 from the display list (stream.c). Core 0 draws.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "scope.h"
#include "stream.h"

/* Pins (hardware/controller/tools/design.py) */
#define PIN_ORBIT_BASE 2    /* GP2..GP8: SIN_SQ COS_SQ SYNC LDAC BLANK MUX_A0 MUX_A1 */
#define PIN_CS_POS     16
#define PIN_CS_SIZE    17
#define PIN_SCK        18
#define PIN_MOSI       19

#define BEAM_CHUNK 32       /* orbits per DMA block: 1 ms */

/* Start core 1 with the output; cfg: blanking phase and settle steps */
void beam_start(const struct stream_cfg *cfg);

/* Core 0: new blanking phase or Y/X trim (@cal); core 1 takes it at its next refill */
void beam_set_cfg(const struct stream_cfg *cfg);

/* Core 0: a list to draw into (not shown and not waiting), then hand it over.
 * The output switches at the end of the list it is showing. */
struct scope_dl *beam_frame_begin(void);
void beam_frame_publish(struct scope_dl *dl);

/* Core 0, for lines.c: the pads are about to go off (true), or on again (false): the lists go on being shown, to nobody,
 * without the DACs' half; then both start again in step */
void beam_rest(bool on);

/* Core 0: stop the output (beam dark) and park core 1 in RAM with its
 * interrupts off, so the flash can be written; then start it again */
void beam_pause(void);
void beam_resume(void);
/* The same with the beam going on: core 1 stays in RAM and shows its last list again and again (lists only, no
 * video; no job, no samples on core 1). Core 0's interrupts are off in between */
void beam_hold(void);
void beam_hold_end(void);
/* Core 1 calls f (in RAM, all it reads, too) with its list each time that begins, before it reads it; NULL: no more */
void beam_animate(void (*f)(struct scope_dl *dl, uint32_t now));

/* A job for core 1 between its refills (which interrupt it): called again and again while it returns true,
 * after an event (__sev()) or the next refill when it returns false. In RAM, no flash. NULL: none, and
 * core 1 is out of the last one when this returns */
void beam_core1_job(bool (*job)(void));
/* Once on core 1, between its refills; returns when it has run */
void beam_core1_call(void (*f)(void));

/* Core 0: video instead of the lists (vfill.h). From the start on until the stop the lists'
 * memory belongs to the caller (its size in *size), and beam_frame_begin() may not be called.
 * Both wait until core 1 has changed over (a few ms, the beam dark) */
struct vframe;
void *beam_video_start(size_t *size);
void beam_video_stop(void);
/* The frame for the next sweep; it stays as it is until busy says the output is done with it */
void beam_video_show(const struct vframe *f);
bool beam_video_busy(const struct vframe *f);

struct beam_stats {
	uint32_t chunks;    /* blocks refilled */
	uint32_t frames;    /* lists started (a list shown twice counts twice) */
	uint32_t fill_us;   /* longest refill */
	uint32_t late;      /* refills that came after their block had started again */
};
void beam_get_stats(struct beam_stats *st, int reset);
