#pragma once
#include <stdint.h>
#include <stdbool.h>
void watchdog_update(void);
void watchdog_reboot(uint32_t pc, uint32_t sp, uint32_t ms);
