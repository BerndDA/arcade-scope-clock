/*
 * The firmware's sprite tracer (firmware/common/scope/sprite.c) on the Mac, for shapes.js sheet bubble: sprites in
 * on stdin (63 bytes, then multi, colour, mc1, mc2), out for each the number of shapes (int32) and the shapes (kind,
 * then 4 floats in pixels from the sprite's top left).
 */
#include <stdio.h>

#include "scope.h"

int main(void)
{
	uint8_t in[67];

	while (fread(in, sizeof in, 1, stdin) == 1) {
		const struct scope_sprite_shape *s;
		const int32_t n = scope_sprite_trace(in, in[63], in[64], in[65], in[66], &s);

		fwrite(&n, sizeof n, 1, stdout);
		for (int i = 0; i < n; i++) {
			const float v[5] = { s[i].kind, s[i].v[0] / 4.0f, s[i].v[1] / 4.0f, s[i].v[2] / 4.0f, s[i].v[3] / 4.0f };

			fwrite(v, sizeof v, 1, stdout);
		}
	}
	return 0;
}
