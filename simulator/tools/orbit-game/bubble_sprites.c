/*
 * BUBBLE BOBBLE's sprites, once: the demo of firmware/common/bubble on our C64 emulator, from bubble.c64 (make bubble
 * in the controller writes it from your disk image). Every sprite it shows, with its colours and what the figure
 * does, as JSON for shapes.js sheet bubble. Game data: the output stays in build/orbit-game.
 *   bubble_sprites bubble.c64 [frames] > bubble-sprites.json
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bubble_game.h"
#include "bubble_mem.h"

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) { (void)reg; (void)val; (void)cycle; }
uint8_t sid_in(uint8_t reg, uint32_t cycle) { (void)reg; (void)cycle; return 0; }

#define MAX 512
static struct { uint8_t data[63], mc, col, mc1, mc2, ptr, fig, what, pose; int frame, n; } seen[MAX];

int main(int argc, char **argv)
{
	static uint8_t state[sizeof(struct c64_state) + 65536];
	FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
	const int frames = argc > 2 ? atoi(argv[2]) : 30000;
	int n = 0;

	if (!f || fread(state, 1, sizeof state, f) != sizeof state) { fprintf(stderr, "usage: bubble_sprites bubble.c64 [frames]\n"); return 1; }
	fclose(f);
	const uint8_t *ram = c64_reset();
	if (!bubble_game_start((const struct c64_state *)state)) { fprintf(stderr, "not Bubble Bobble's state\n"); return 1; }
	srand(1);
	for (int t = 0; t < frames; t++) {
		if (!bubble_game_demo((uint32_t)rand())) break;
		if (bubble_game_demo_over()) bubble_game_start((const struct c64_state *)state);
		const unsigned bank = (3u - (c64_vic_bank() & 3u)) * 0x4000u, screen = bank + (c64_vic(0x18) >> 4) * 0x400u;
		for (int i = 0; i < 8; i++) {
			if (!(c64_vic(0x15) >> i & 1)) continue;
			const uint8_t ptr = ram[screen + 0x3f8 + i], *d = ram + bank + ptr * 64u;
			const uint8_t mc = c64_vic(0x1c) >> i & 1, col = c64_vic(0x27 + i) & 15, mc1 = c64_vic(0x25) & 15, mc2 = c64_vic(0x26) & 15;
			int k;

			for (k = 0; k < n; k++) {
				if (!memcmp(seen[k].data, d, 63) && seen[k].mc == mc && seen[k].col == col && seen[k].mc1 == mc1 && seen[k].mc2 == mc2) break;
			}
			if (k < n) { seen[k].n++; continue; }
			if (n == MAX) continue;
			memcpy(seen[n].data, d, 63);
			seen[n].mc = mc; seen[n].col = col; seen[n].mc1 = mc1; seen[n].mc2 = mc2; seen[n].ptr = ptr; seen[n].fig = (uint8_t)i;
			seen[n].what = ram[BB_PLAYER + i]; seen[n].pose = ram[BB_FRAME + i]; seen[n].frame = t; seen[n].n = 1;
			n++;
		}
	}
	printf("[");
	for (int k = 0; k < n; k++) {
		printf("%s\n{\"ptr\":%d,\"fig\":%d,\"what\":%d,\"pose\":%d,\"mc\":%d,\"col\":%d,\"mc1\":%d,\"mc2\":%d,\"frame\":%d,\"n\":%d,\"data\":[",
		       k ? "," : "", seen[k].ptr, seen[k].fig, seen[k].what, seen[k].pose, seen[k].mc, seen[k].col, seen[k].mc1, seen[k].mc2, seen[k].frame, seen[k].n);
		for (int j = 0; j < 63; j++) printf("%s%d", j ? "," : "", seen[k].data[j]);
		printf("]}");
	}
	printf("\n]\n");
	fprintf(stderr, "%d sprites\n", n);
	return 0;
}
