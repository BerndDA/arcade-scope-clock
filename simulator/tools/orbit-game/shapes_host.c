/*
 * VICE's scopegame.c on the Mac, for shapes.js: states in on stdin (struct scopegame_state, one after
 * the other), out for each the number of shapes (int32, -1: not a stage) and the shapes.
 */
#include <stdio.h>

#include "scopegame.h"

int main(void)
{
	static scopegame_state_t st;
	static scopegame_shape_t s[SCOPEGAME_MAX];

	while (fread(&st, sizeof st, 1, stdin) == 1) {
		int32_t n = scopegame_shapes(&st, s, SCOPEGAME_MAX);

		fwrite(&n, sizeof n, 1, stdout);
		if (n > 0) fwrite(s, sizeof s[0], (size_t)n, stdout);
	}
	return 0;
}
