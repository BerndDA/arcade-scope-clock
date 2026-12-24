/*
 * The Mac viewer (simulator/pico.html): without the circle generator or the
 * SID board, the Pico sends what it would put out over the USB serial port
 * (the display list, every SID write: SID TUNES and the clock's own sounds;
 * SNES TUNES' writes to the SIDKick as the SNES' sound chip),
 * and the browser draws the picture and plays the sound with the
 * simulator's parts.
 *
 * Off at the start. The page turns it on with byte 0x02 (again: everything
 * from the start, for a page whose sound was off) and off with 0x03;
 * it also stops when the port closes. Binary packets go between the log
 * lines, never inside one:
 *
 *   0xFE 'V' type, then escaped: len(u16) payload[len] sum(u8: payload bytes added)
 *
 * Escaped: the bytes 0xFD, 0xFE, 0xFF as 0xFD followed by 0, 1, 2. So 0xFE
 * only ever starts a packet (log text is ASCII), and no 0xFF is sent at all.
 *
 *   'F' a frame:   t_us(u32) n(u16) orbits(u16) then n struct scope_orbit (16 bytes),
 *                  then flags(u8): bit 0 VIEWER_TUNES, bit 1 VIEWER_SCREEN (bits 2
 *                  and 3 are valid), bit 2 VIEWER_ROUND (SCREEN TUBE, else SCOPE),
 *                  bit 3 VIEWER_DG7_74A (a TUBE=DG7-74A build), bit 4 VIEWER_CHIP
 *                  (bit 5 is valid), bit 5 VIEWER_8580 (the SID chip in use, else
 *                  the 6581: SID CHIP, with AUTO the tune's). A page that reads
 *                  no flags ignores the byte; firmware that sends none means 0
 *   'S' SID writes: t_us(u32) clock_hz(u32) n(u16) then n x (due_us u32, reg u8, val u8)
 *   'N' writes to the SNES' sound chip (../../../common/snes/slink.h):
 *       t_us(u32) n(u16) then n x (due i16: 4 us each after t_us, adr u8, val u8)
 *   'R' SID reset, the SNES' chip too (a new tune, or the tune stopped; when turned on, followed
 *       by the 25 registers as they are)
 *
 * All little-endian; t_us and due_us are time_us_32().
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "scope.h"

/* A byte from the serial input: true if it was the viewer's (0x02, 0x03) */
bool viewer_key(int c);
bool viewer_on(void);

/* A frame's flag: SID TUNES, SNES TUNES or the web radio on screen, no game or menu to answer. The page
 * then shows the picture as late as it plays the sound, so the two match;
 * otherwise as soon as it comes, so a game doesn't lag behind the pad. */
#define VIEWER_TUNES   0x01   /* the picture waits for the sound */
#define VIEWER_SCREEN  0x02   /* the next two bits say which screen */
#define VIEWER_ROUND   0x04   /* the round tube (SCREEN TUBE), not the scope */
#define VIEWER_DG7_74A 0x08   /* the tube is the DG7-74A */
#define VIEWER_CHIP    0x10   /* the next bit says which SID chip */
#define VIEWER_8580    0x20   /* the 8580, not the 6581 */

/* From the main loop, once a frame: the display list with its flags, then
 * the SID writes collected since the last frame */
/* dl NULL: no new picture, only the SID writes */
void viewer_frame(const struct scope_dl *dl, uint8_t flags);
/* A SID write as it goes to the bus (tunes.c, sound.c), the SID's reset */
void viewer_sid(uint32_t due_us, uint8_t reg, uint8_t val, uint32_t clock_hz);
void viewer_sid_reset(void);
/* A write to the SNES' sound chip (snes_tunes.c) */
void viewer_snes(uint32_t due_us, uint8_t adr, uint8_t val);
uint32_t viewer_began(void);   /* counts each start: the page knows nothing of the sound RAM yet */
/* Since it was turned on: frames not sent because the page fell behind, SID writes lost */
void viewer_stats(uint32_t *frames_skipped, uint32_t *sid_lost);
