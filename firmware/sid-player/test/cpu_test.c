/*
 * Runs Klaus Dormann's 6502_functional_test.bin (not in the repo; see
 * README) against cpu6502.c. Passes when the PC sticks at $3469.
 */
#include "../src/cpu6502.h"

#include <stdio.h>

static uint8_t mem[0x10000];

uint8_t c64_read(uint16_t a) { return mem[a]; }
void c64_write(uint16_t a, uint8_t v) { mem[a] = v; }

int main(int argc, char **argv)
{
	struct cpu6502 c = {.pc = 0x0400, .sp = 0xff, .p = FLAG_U | FLAG_I};
	FILE *f = fopen(argc > 1 ? argv[1] : "6502_functional_test.bin", "rb");

	if (!f || fread(mem, 1, sizeof(mem), f) != sizeof(mem)) {
		fprintf(stderr, "cannot read test binary\n");
		return 2;
	}
	fclose(f);
	for (;;) {
		uint16_t pc = c.pc;

		cpu_step(&c);
		if (c.pc == pc) {
			printf("trapped at $%04X after %u cycles: %s\n", pc, c.cycles,
			       pc == 0x3469 ? "PASS" : "FAIL");
			return pc == 0x3469 ? 0 : 1;
		}
	}
}
