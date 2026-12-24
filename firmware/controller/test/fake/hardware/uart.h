#pragma once
#include "../fake.h"
/* the wire back, UART0's receiver: 32 bytes, the one that is read is gone (snes_test.c) */
struct fake_uart { uint32_t dr; };
#define uart0 0
#define GPIO_FUNC_UART 2
#define UART_UARTDR_FE_BITS 0x100u
#define UART_UARTDR_BE_BITS 0x400u
bool uart_is_readable(int u);
struct fake_uart *uart_get_hw(int u);
