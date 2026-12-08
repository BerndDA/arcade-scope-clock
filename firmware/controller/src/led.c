/* The status LED, see led.h */
#include "led.h"

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

void led_poll(bool time_known, bool network_stored, bool pad_connected, bool pad_pressed)
{
	static int last = -1;
	static uint32_t dark_until;
	uint32_t now = to_ms_since_boot(get_absolute_time());
	uint32_t ph = now % 2000;   /* phase in the 2 s pattern */
	bool on;

	if (pad_pressed) dark_until = now + 80;
	if (!time_known && !network_stored) on = ph < 80;
	else if (!time_known) on = (now % 250) < 125;
	else if (!pad_connected) on = ph < 80 || (ph >= 250 && ph < 330);
	else on = (int32_t)(now - dark_until) >= 0;

	if ((int)on == last) return;   /* the chip only on a change: it goes over SPI */
	last = on;
	cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
}
