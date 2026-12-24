/*
 * A SNES for a game drawn anew: both processors (w65.c, spc.c), memory, DMA, the ports, the interrupts, the DSP-1
 * (smk.h's smk_dsp_*). No picture and no sound: what the game writes for them is only kept. Time by the line, close to
 * the console's; an HDMA costs its time but writes nothing.
 * With CON_LOROM: a cartridge of that kind instead, without a maths chip (F-Zero).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "spc.h"
#include "w65.h"

struct con_dma { uint8_t mode, port, bank, ibank; uint16_t adr, size; };

struct console {
	struct w65 cpu;
	struct spc spc;
	const uint8_t *rom;       /* HiROM (CON_LOROM: LoROM), 512 KB */
	uint8_t *ram, *vram, *aram;   /* 128, 64 and 64 KB (and a byte after each) */
	uint8_t sram[2048];
	uint8_t oam[544], cg[512];
	uint16_t ppu[64];         /* registers written once: the byte; twice (scroll, mode 7): the word */
	uint8_t twice, bright;
	uint16_t vadr, vread, oadr, oset, cadr;
	uint8_t vmode, olow, clow;
	struct con_dma dma[8];
	uint8_t hdma;
	int32_t hline;            /* (CON_LOROM) what it takes of a line */
	uint32_t port;            /* $2181-$2183 */
	/* the interrupts */
	uint8_t mode, nmi, irq;   /* $4200; flags to be read */
	uint16_t vtime, htime;
	uint16_t pad, latch;
	uint8_t strobe;
	uint8_t mul;
	uint16_t div, quot, prod;
	/* time: master cycles from line 0 */
	int32_t now, given, rate, next;
	bool vblank, done;
	uint32_t frames;
	/* the sound's side */
	uint8_t in[4], out[4], dsp[128], dspadr;
	int32_t heard, budget;    /* its cycles since the frame's begin; given to it now */
	uint32_t ticks0;
	struct { uint8_t on, target, divider, count; uint32_t last; } timer[3];
	uint32_t dspwrites;
};

/* The memory's four pointers are set before; ipl: the sound side's boot ROM, 64 bytes */
void con_reset(struct console *c, const uint8_t *ipl);
/* the pages, after a state was loaded into c */
void con_pages(struct console *c);
/* until the next vertical blank; the pad's bits as in $4218: B Y select start up down left right A X L R */
void con_frame(struct console *c, uint16_t pad);

/* Who wants to hear: each write to the sound chip, at its time in the chip's samples (534 a frame); the time now */
extern void (*con_dsp)(struct console *c, uint32_t t, uint8_t adr, uint8_t val);
uint32_t con_dsp_time(const struct console *c);

extern uint32_t (*con_clock)(void);        /* a stopwatch, if any; */
extern uint32_t con_spc_time;              /* the sound processor's part in con_frame */
