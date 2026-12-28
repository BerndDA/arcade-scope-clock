/*
 * The programs the boot loader starts (boot.h), by name: KART, JACK, ... A program's name is its target's in CMake
 * without "scope_", in capitals, 8 letters at most; what people read is its description there (pico_set_program_description).
 * Both lie in the image, where picotool finds them, too. So nobody needs a list of the games: not the loader, the clock
 * or the server's script. By itself, without the Pico's headers: for the clock's menu and the tests on the Mac.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* In the note, and at the start of the loader's record. 1, 3 to 6: the numbers the games had once; the ones built then
 * note their own after a crash: also "the game that lies there" */
enum { BOOT_CLOCK = 0, BOOT_WHOLE = 2 /* what takes the clock's room, too: Doom */, BOOT_GAME = 7 };
#define BOOT_NAME  9            /* with the 0 */
#define BOOT_TITLE 17

/* A text from an image's "binary info": the SDK's table of pointers, all as if it lay at 0x10000000 */
static inline void program_text(const uint8_t *image, uint32_t room, uint32_t id, char *out, size_t n)
{
	const uint32_t *const w = (const uint32_t *)image;
	unsigned at = 0;

	out[0] = 0;
	while (at < 256 && (w[at] != 0x7188EBF2u || w[at + 4] != 0xE71AA390u)) at++;
	if (at == 256) return;
	const uint32_t from = w[at + 1] - 0x10000000u, to = w[at + 2] - 0x10000000u;
	if (from > to || to > room || from % 4) return;
	for (uint32_t p = from; p + 4 <= to; p += 4) {
		const uint32_t e = w[p / 4] - 0x10000000u;             /* its kind, 6 a text; which one; where */
		if (e > room - 12 || e % 4 || (w[e / 4] & 0xFFFF) != 6 || w[e / 4 + 1] != id) continue;
		for (uint32_t t = w[e / 4 + 2] - 0x10000000u; n > 1 && t < room && image[t] >= ' ' && image[t] <= '~'; n--) *out++ = (char)image[t++];
		*out = 0;
		return;
	}
}
/* "" if it has none */
static inline void program_name(const uint8_t *image, uint32_t room, char name[BOOT_NAME])
{
	char s[6 + BOOT_NAME];

	program_text(image, room, 0x02031C86u, s, sizeof s);
	name[0] = 0;
	if (strncmp(s, "scope_", 6)) return;
	for (int i = 0; i < BOOT_NAME; i++) name[i] = (char)(s[6 + i] >= 'a' && s[6 + i] <= 'z' ? s[6 + i] - 32 : s[6 + i]);
}
static inline void program_title(const uint8_t *image, uint32_t room, char title[BOOT_TITLE])
{
	program_text(image, room, 0xB6A07C19u, title, BOOT_TITLE);
}
