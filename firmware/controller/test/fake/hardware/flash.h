#pragma once
#include <stdint.h>
#include "fake.h"
#define FLASH_PAGE_SIZE 256u
#define FLASH_SECTOR_SIZE 4096u
#define __no_inline_not_in_flash_func(f) f
#define __dsb() ((void)0)
void flash_range_erase(uint32_t at, uint32_t n);
void flash_range_program(uint32_t at, const uint8_t *d, uint32_t n);
uint32_t save_and_disable_interrupts(void);
void restore_interrupts(uint32_t s);
void sleep_us(uint64_t us);
