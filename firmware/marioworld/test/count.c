/* Which instructions the game uses, for hot65.txt and hotspc.txt (common/snes/hot.js): `count rom.sfc - FRAMES [KEYS ...]`,
 * the keys from the map on (host.h); without: the tests' run, from power on */
#include "host.h"

uint32_t w65_count[1024], spc_count[256];

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	host_load(argv[1], rom, 0x80000);
	host_on();
	if (argc > 4) host_map();
	for (int n = 1; n <= atoi(argv[3]); n++) if (argc > 4) host_frame(n, argv + 4, argc - 4); else con_frame(&c, way_keys(ram, n, WAY_RUN_LEVEL, false));
	static const char *const M[] = { "ww", "wb", "bw", "bb" };
	for (int i = 0; i < 1024; i++) if (w65_count[i]) printf("%s_%02x %u\n", M[i >> 8], i & 255, w65_count[i]);
	for (int i = 0; i < 256; i++) if (spc_count[i]) printf("%02x %u\n", i, spc_count[i]);
	return 0;
}
