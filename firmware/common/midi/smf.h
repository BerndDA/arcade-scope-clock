/* Standard MIDI files (.mid, format 0 and 1) as one list of channel messages in time. Host only (malloc). */
#pragma once

#include <stddef.h>
#include <stdint.h>

struct smf_event {
	uint64_t us;         /* from the start */
	uint32_t order;      /* in the file, for equal times */
	uint8_t status, d1, d2;
};
/* The events, sorted; *n how many. NULL if it isn't a MIDI file (free() them) */
struct smf_event *smf_read(const uint8_t *data, size_t len, int *n);
struct smf_event *smf_load(const char *path, int *n);
