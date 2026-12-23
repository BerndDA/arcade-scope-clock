/* A checksum over the console's three memories */
#pragma once
#include "../console.h"
static inline uint32_t sum(const struct console *c)
{
	const uint8_t *const m[3] = { c->ram, c->vram, c->aram };
	const uint32_t n[3] = { 0x20000, 0x10000, 0x10000 };
	uint32_t s = 2166136261u;
	for (int k = 0; k < 3; k++) for (uint32_t i = 0; i < n[k]; i++) s = (s ^ m[k][i]) * 16777619u;
	return s;
}
