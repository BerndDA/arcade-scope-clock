/* The tests' run on the Mac: `run rom.sfc`: the memory's checksum every 200 frames, as the Pico's `m` tells them */
#include "host.h"
#include "sum.h"

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	host_load(argv[1], rom, 0x80000);
	host_on();
	for (int i = 1; i <= WAY_RUN; i++) {
		con_frame(&c, way_keys(ram, i, WAY_RUN_LEVEL, false));
		if (i % 200 == 0) printf("%d %08x\n", i, sum(&c));
	}
	return 0;
}
