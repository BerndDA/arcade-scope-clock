/*
 * The SID board's bus: 16-bit words into two 74HC595 over SPI (latched by
 * RCLK, wired as the SPI chip select), CS# pulsed per write, PHI2 at 1 MHz.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

int sid_bus_init(void);

/* Write one SID register (0..0x18). */
void sid_bus_write(uint8_t reg, uint8_t val);

/* Hold RES# low for 20 PHI2 cycles: all registers to zero, silence. */
void sid_bus_reset(void);

/* PAM8302 shutdown pin (through the 595). */
void sid_bus_amp(bool on);
