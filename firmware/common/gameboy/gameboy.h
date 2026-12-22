/*
 * A Game Boy (the grey one, DMG) without sound: Peanut-GB (peanut_gb/, MIT) behind a small interface, and its
 * screen as the bits of a VIDEO frame (the controller's vfill.h). Plain C, no platform code.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GAMEBOY_W 160
#define GAMEBOY_H 144
#define GAMEBOY_FRAME_US 16743u      /* 70224 cycles at 4.194304 MHz: 59.73 frames a second */

enum { GAMEBOY_A = 0x01, GAMEBOY_B = 0x02, GAMEBOY_SELECT = 0x04, GAMEBOY_START = 0x08,
       GAMEBOY_RIGHT = 0x10, GAMEBOY_LEFT = 0x20, GAMEBOY_UP = 0x40, GAMEBOY_DOWN = 0x80 };

/* A line of the picture: 160 shades, 0 the lightest .. 3 */
typedef void (*gameboy_line_fn)(const uint8_t *shades, int line);

/* Switch on with a cartridge. mem (8-byte aligned) holds the machine and the cartridge's RAM until the end, rom
 * stays readable. NULL, or why it can't run (for the screen, upper case) */
const char *gameboy_init(void *mem, size_t size, const uint8_t *rom, uint32_t rom_size, gameboy_line_fn line);
/* The ROM's first n bytes, also at copy (faster memory); NULL, 0: no longer */
void gameboy_rom_copy(const uint8_t *copy, uint32_t n);
void gameboy_buttons(uint8_t pressed);   /* GAMEBOY_* */
/* One frame; draw false: without its picture. False: the game ran into an opcode there is none for, over */
bool gameboy_frame(bool draw);

/* Its memory between two frames, for a scene that draws the game its own way (../marioland): the tiles and maps, the
 * sprites' list, the work RAM, $FF00 on. */
struct gameboy_view { const uint8_t *vram, *oam, *wram, *high; };
struct gameboy_view gameboy_look(void);
size_t gameboy_used(void);               /* bytes of mem the machine has */

/* ---- the picture as lines (gbraster.c): one orbit a line, out a little above its middle and back a little below,
 * 512 steps an orbit. Greys: a step lit or not by a threshold that changes along the line and from line to line
 * and frame to frame; the light evened out along the line (the beam slows down towards its ends) */
#define GBR_STEPS 512
#define GBR_ROW (GBR_STEPS / 8)
#define GBR_BYTES (GAMEBOY_H * GBR_ROW)
#define GBR_LINE_E 0.392699f         /* an ellipse's half height, in orbits' pitches: the lines evenly spaced (ringvideo.js) */

struct gbr_tables {
	uint16_t rise[GAMEBOY_W], fall[GAMEBOY_W];   /* the steps at which the beam goes from pixel x - 1 to x, and back */
	uint32_t lit[8][3][GBR_STEPS / 32];          /* the steps lit for shade 0, 1, 2 (3: none), by the threshold's phase */
	uint8_t x0;                                  /* the pixel under step 0 */
};
/* The pixel under step k, and how many shades are lit there (those below) */
int gbr_pixel(int k, float phase);
int gbr_shades_lit(int k, float phase, int p);
/* phase: degrees of the orbit the beam is ahead of its step (play.js's --phase) */
void gbr_init(struct gbr_tables *t, float phase);
/* A line: GBR_ROW bytes */
void gbr_line(const struct gbr_tables *t, const uint8_t *shades, int line, unsigned frame, uint32_t *bits);
