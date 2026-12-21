/*
 * The Vectrex, for the clock: its 6809, the 6522 VIA, the analog side that moves the beam and the AY-3-8912,
 * after Vectrex_EMU (github.com/hugonl31/Vectrex_EMU), whose timings were measured on a real Vectrex. GPL-3.0
 * (LICENSE here). Portable C, float only, no platform code: the controller and the host test share it.
 *
 * What comes out is the beam's path, frame by frame: lines (start, end, intensity), as the analog side draws
 * them. The phosphor, the tube's look, the overlays: the clock's own tube does those. A frame ends where the
 * game restarts its frame timer (the BIOS's Wait_Recal writes timer 2), so a picture is never half of one
 * frame and half of the next.
 *
 * Units: the beam in Vectrex units, 0, 0 the screen's middle, x to the right, y up; the screen about
 * +-16500 wide and +-20500 high (VX_HALF_W, VX_HALF_H).
 */
#ifndef VECTREX_H
#define VECTREX_H

#include <stdbool.h>
#include <stdint.h>

#define VX_HZ        1500000      /* the 6809's clock */
#define VX_FRAME     30000        /* cycles in a frame of the BIOS's (Vec_Rfrsh): 50 Hz */
#define VX_HALF_W    16500
#define VX_HALF_H    20500

/* One stroke of the beam. x0 == x1 and y0 == y1: a dot (the beam rested there for cycles) */
struct vx_line {
	int16_t x0, y0, x1, y1;
	uint8_t z;                    /* intensity, 1..127 */
	uint8_t flags;                /* VX_LINE_* */
	uint16_t cycles;              /* how long the beam was lit on it (cycles, at most 65535) */
};
#define VX_LINE_TEXT 1            /* drawn by the BIOS's raster text (Print_Str) */

/* The caller's memory: the BIOS (8 KB), the cartridge (up to 64 KB; above 32 KB two banks on PB6, the
 * rest mirrored; NULL or 0 bytes: no cartridge, the BIOS plays Mine Storm) and room for two frames'
 * lines, lines_max each (the caller's RAM: the controller lends the C64 emulator's). All must stay valid until
 * the next vx_init. */
struct vx_setup {
	const uint8_t *bios;
	const uint8_t *cart;
	uint32_t cart_size;
	struct vx_line *lines;        /* 2 * lines_max */
	int lines_max;
	uint32_t audio_hz;            /* the sound's sample rate (vx_audio), 0: no sound */
	bool apart;                   /* the analog side runs apart, in vx_analog (another core or thread) */
};

/* Power on */
void vx_init (const struct vx_setup *s);
/* The RESET button: the RAM is kept (the BIOS starts warm, without its intro) */
void vx_reset_button (void);

/* Run the Vectrex for cycles (VX_FRAME: one frame). Lines go to the frame being drawn; true if a frame
 * was finished meanwhile (vx_frame has it; apart: the frame was cut, vx_analog finishes it) */
bool vx_run (uint32_t cycles);
/* The last finished frame: its lines, until the next one is finished. Apart, between vx_frame_hold and
 * vx_frame_release: meanwhile vx_analog waits before it finishes another */
const struct vx_line *vx_frame (int *n);
void vx_frame_hold (void);
void vx_frame_release (void);

/* Apart (vx_setup.apart): the analog side as far as vx_run has got. Returns false if there was nothing to do.
 * Only one caller at a time, not during vx_init or vx_reset_button. vx_analog_behind: work is left */
bool vx_analog (void);
bool vx_analog_behind (void);
/* Lines the last finished frame didn't have room for */
int vx_frame_dropped (void);

/* The controllers. buttons: bit 0-3 the four buttons (1 = pressed) of controller 1, bit 4-7 controller 2's;
 * the sticks 0..255, 128 the middle: x to the right, y up */
void vx_input (uint8_t buttons, uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);

/* The sound since the last call: up to max samples (-1..1) at audio_hz. The AY and the DAC as the console's
 * speaker gets them (its AC coupling, a little low-pass). Returns how many */
int vx_audio (float *buf, int max);
/* The samples computed (on, the default) or not: a player of the AY's registers (vx_psg_writes) needs none */
void vx_audio_synth (bool on);
/* The AY's register writes since the last call, with their cycle (vx_cycle's), up to max; the last 64 kept */
struct vx_psg_write { uint32_t at; uint8_t reg, val; };
int vx_psg_writes (struct vx_psg_write *buf, int max);
/* How often the DAC changed on the sound line since the last call: a game playing samples through it */
uint32_t vx_dac_changes (void);
/* The AY's registers 0..15 now (for a player that starts late) */
const uint8_t *vx_psg_regs (void);
/* The cycle the 6809 has got to (its low 32 bits) */
uint32_t vx_cycle (void);

/* For the statistics: cycles run, of them with the analog side at rest (counted only), unknown opcodes */
struct vx_stats {
	uint64_t cycles, quiet;
	unsigned long bad_ops;
	uint32_t frames;
	uint32_t cpu_ticks;           /* the platform's VX_TICKS_ADDR counter's ticks spent in the 6809 (0 without) */
	uint32_t alg_ticks;           /* the same, in the analog side */
	uint32_t wait_ticks;          /* the same, the 6809 waiting for the analog side (apart: its log full) */
};
void vx_get_stats (struct vx_stats *st);
unsigned vx_pc (void);

#endif
