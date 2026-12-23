/* A song of the SNES, an .spc file: a snapshot of its sound side. Its program runs on our sound processor (spc.c),
 * alone, without a console; what it writes to the sound chip is told to `out` (schip.c, or slink.h's other end).
 * What it asks of the chip is answered by sdsp.c. Not together with console.c. No platform code */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sdsp.h"
#include "spc.h"

#define STUNE_FILE 0x10200

struct stune {
	struct spc spc;                 /* (the first) */
	struct sdsp chip;
	void (*out)(uint32_t t, uint8_t adr, uint8_t val);      /* t: in samples from the song's begin, 32,000 a second */
	uint64_t cycles;                /* before this run; */
	int32_t budget;                 /* given to it */
	uint8_t adr, in[4];
	struct { uint8_t on, target, divider, count; uint64_t last; } timer[3];
	char title[33], game[33], artist[33];
	uint32_t seconds, fade_ms;      /* 0: the file doesn't say */
};

/* ram: 64 KB and a byte. False: not such a file. The chip's registers are then in chip.reg, with the voices to be
 * started in $4C (slink_all takes them, or stune_registers tells them) */
bool stune_load(struct stune *s, const uint8_t *file, size_t size, uint8_t *ram);
/* The same in pieces, the RAM already there (the clock fetches the file to where it plays): the file's first 256 bytes, the chip's 128 registers, the 64
 * bytes of RAM under the boot ROM (NULL: none) */
bool stune_is(const uint8_t *file, size_t size);
void stune_begin(struct stune *s, const uint8_t *head, const uint8_t *dsp, const uint8_t *under, uint8_t *ram);
void stune_registers(struct stune *s);
/* On to sample number t */
void stune_run(struct stune *s, uint32_t t);
uint32_t stune_time(const struct stune *s);
