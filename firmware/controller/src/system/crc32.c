/* crc32.h, a nibble at a time */
#include "crc32.h"

uint32_t crc32(const void *data, uint32_t n) { return crc32_on(0, data, n); }
uint32_t crc32_on(uint32_t crc, const void *data, uint32_t n)
{
	static const uint32_t t[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};

	crc = ~crc;
	for (const uint8_t *p = data; n--; p++) {
		crc ^= *p;
		crc = crc >> 4 ^ t[crc & 15];
		crc = crc >> 4 ^ t[crc & 15];
	}
	return ~crc;
}
