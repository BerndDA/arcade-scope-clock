/* The Pico's flash on the Mac, for test/saves.c */
#pragma once
#include <stddef.h>
#include <stdint.h>
#define FLASH_SECTOR_SIZE 4096u
#define FLASH_PAGE_SIZE 256u
void flash_range_erase(uint32_t at, size_t n);
void flash_range_program(uint32_t at, const uint8_t *p, size_t n);
