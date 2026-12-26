#pragma once
#include <stdint.h>
extern uint8_t fake_flash[];
#define XIP_NOCACHE_NOALLOC_NOTRANSLATE_BASE ((uintptr_t)fake_flash)
