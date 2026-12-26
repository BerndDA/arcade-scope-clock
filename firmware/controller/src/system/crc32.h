/* zlib's crc32, by which the server's files are named and checked (tools/serve.py) */
#pragma once

#include <stdint.h>

uint32_t crc32(const void *data, uint32_t n);
uint32_t crc32_on(uint32_t crc, const void *data, uint32_t n);   /* and on, behind what gave crc */
