/* The stick's files for the clock (../../../common/snes/sfile.h), without hardware: requests in, pieces out */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sfile.h"

#define PIECE 8192u     /* read at once: each time costs the stick 2 to 3 ms besides */
struct piece {
	uint8_t what, number, speed;
	uint32_t at, len;
	uint32_t b[PIECE / 4];
};

enum sfile_result stick_mount(void);    /* with a new stick */
/* Answers a request: room gives a free piece (NULL: another request has come, or the stick is gone), push sends it on its way */
void stick_serve(const struct sfile_ask *a, struct piece *(*room)(void), void (*push)(void));
/* A whole file to `to`; go, asked now and then: false stops it (SFILE_BROKEN). *size: how large it is, also if it is too large (> max: nothing is read) */
enum sfile_result stick_read(const char *name, uint8_t *to, uint32_t max, uint32_t *size, bool (*go)(void));
void stick_says(struct piece *p, const struct sfile_ask *a, enum sfile_result r, uint32_t size);
/* The piece's next packet to out, *done of it are gone already. Returns its length, 0: there is no more */
uint32_t stick_packet(const struct piece *p, uint32_t *done, uint8_t *out);
