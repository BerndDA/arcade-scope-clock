// The SID board (hardware/sid) on the ESP32, the same bus as the controller
// and the nRF test player drive: 16-bit words into two 74HC595 over SPI,
// latched by RCLK, CS# pulsed per write, PHI2 at 1 MHz. Write-only.
//   J1 pin 7 PHI2 = GPIO21, 8 CS# = GPIO19, 9 OE# = GPIO22, 11 SCK = GPIO18,
//   12 SER = GPIO23, 13 RCLK = GPIO13, 1/15 = 3V3, 2/10/14/16 = GND.
// Without the board connected the writes go nowhere, harmlessly.
#pragma once
#include <stdint.h>

void sidBusBegin();                          // PHI2 on, reset, then the amplifier on
void sidBusWrite(uint8_t reg, uint8_t val);  // one SID register (0..0x18), about 5 us; from any task
void sidBusReset();                          // RES# low for 20 PHI2 cycles: silence
