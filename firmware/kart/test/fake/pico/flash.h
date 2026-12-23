#pragma once
#include <stdint.h>
int flash_safe_execute(void (*f)(void *), void *p, uint32_t ms);
