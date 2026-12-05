// Host stand-in for the ESP-IDF header (tools/preview.cpp)
#pragma once
#include <stdint.h>
#include <stdlib.h>
static inline uint32_t esp_random(void) { return (uint32_t)random() << 1 ^ (uint32_t)random(); }
