/* back.h */
#include "back.h"

#include "hardware/gpio.h"
#include "hardware/structs/sio.h"
#include "hardware/uart.h"

#include "pins.h"

static bool on;
static uint32_t speed;

bool back_phi2(void)
{
	uint32_t n = 0, was = 1;
	for (int i = 0; i < 400; i++) { const uint32_t in = sio_hw->gpio_in >> PIN_PHI2 & 1; n += in & ~was; was = in; }
	return n > 3;
}

void back_off(void)
{
	if (!on) return;
	on = false;
	gpio_init(PIN_A8);              /* an input again */
	uart_deinit(uart1);
}

bool back_at(uint32_t baud)
{
	if (!back_phi2()) { back_off(); return false; }
	if (!on) {
		uart_init(uart1, baud);
		gpio_set_function(PIN_A8, GPIO_FUNC_UART);
		on = true;
	} else if (baud != speed) {
		if (uart_get_hw(uart1)->fr & UART_UARTFR_BUSY_BITS) return false;
		uart_set_baudrate(uart1, baud);
	}
	speed = baud;
	return true;
}

bool back_ready(void)
{
	return back_at(SBACK_BAUD) && uart_get_hw(uart1)->fr & UART_UARTFR_TXFE_BITS;  /* the last one is gone: this one has room, nobody waits */
}

void back_send(const struct sback *s)
{
	uint8_t b[SBACK_SIZE];

	sback_pack(b, s);
	for (int i = 0; i < SBACK_SIZE; i++) uart_get_hw(uart1)->dr = b[i];
}

void back_bytes(const uint8_t *b, uint32_t n)
{
	back_ready();
	if (on) uart_write_blocking(uart1, b, n);
}
