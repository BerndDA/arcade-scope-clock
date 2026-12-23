/* What src/bench.c gives on the Mac: the chip must say the same */
#include <stdio.h>
#include "bench.h"
int main(void)
{
	static struct schip c;
	static uint8_t ram[0x10000];
	bench_start(&c, ram);
	printf("%08x\n", bench_run(&c, 2166136261u, 32000));
	return 0;
}
