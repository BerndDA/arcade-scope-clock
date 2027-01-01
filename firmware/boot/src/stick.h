/*
 * Files from the USB stick on the SIDKick, for load.c: the loader's own short way to it. In the clock that is sid_bus.c and
 * stick.c (../../controller/src/sound), which don't fit here: there is no sound, no queue and no SID here, only the SIDKick
 * as the SNES' sound chip (../../sidkick), which reads the stick, and its wire back. The protocol: ../../common/snes/sfile.h.
 * No interrupt: whoever asked looks. What comes the DMA puts aside, 128 KB, 0.4 s of it, also while the flash is written.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STICK_FOLDER "scope-clock"

/* The SIDKick is started anew as the SNES' sound chip, 0.1 to 1.4 s. False: it isn't there, or has no such firmware */
bool stick_start(void);
void stick_ask(const char *path);       /* as the server's: "/games.txt". Stops the one before */
void stick_off(void);

enum stick_look { STICK_COMES, STICK_NOT_THERE, STICK_NO_STICK };       /* not there: the file */
/* Hands on what came, at most `most` bytes. Again and again, at least every 0.4 s: else it asks for the lost ones anew */
enum stick_look stick_look(uint32_t most, void (*take)(uint32_t at, const uint8_t *d, uint32_t n));
uint32_t stick_size(void);              /* the file's; 0: not known yet */
