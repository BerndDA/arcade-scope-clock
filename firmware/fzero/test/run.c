/* The measurement's run on the Mac: `run rom.sfc ipl.bin FRAMES`: the memory's checksum every 100 frames */
#include "game.h"
#include "host.h"
#include "sum.h"

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	host_load(argv[1], rom, 0x80000);
	host_on();
	for (int i = 1; i <= atoi(argv[3]); i++) {
		con_frame(&c, keys(i));
		if (i % 100 == 0) printf("%d %08x\n", i, sum(&c));
	}
	return 0;
}
