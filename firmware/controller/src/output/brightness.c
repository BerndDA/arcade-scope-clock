/* The tube's brightness, see brightness.h */
#include "brightness.h"

#ifndef SID_BUS_PARALLEL

#include <stdint.h>

#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define PIN_SDA 14
#define PIN_SCL 15
#define BUS     i2c1
#define MCP4725 0x60
#define TIMEOUT_US 3000              /* the longest transfer, 6 bytes at 100 kHz, takes 0.6 ms */

static bool there, changed;
static int code;

/* Level 1 to 10 in even steps of the grid's voltage. The light isn't linear in it: a table measured on the tube
 * belongs here (#8) */
static int code_of(int level)
{
	return (BRIGHTNESS_MAX - level) * BRIGHTNESS_CODE_DARK / (BRIGHTNESS_MAX - 1);
}

static bool send(const uint8_t *b, unsigned n)
{
	if (i2c_write_timeout_us(BUS, MCP4725, b, n, false, TIMEOUT_US) == (int)n) return true;
	there = false;
	return false;
}

bool brightness_look(void)
{
	uint8_t b[5];

	i2c_init(BUS, 100000);   /* anew each time: after a transfer that hung, too */
	gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
	gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
	gpio_pull_up(PIN_SDA);   /* beside the board's 4.7k: a bare Pico's lines are high, too */
	gpio_pull_up(PIN_SCL);
	/* Status, the DAC's register (12 bits from the left), the EEPROM */
	there = i2c_read_timeout_us(BUS, MCP4725, b, sizeof b, false, TIMEOUT_US) == (int)sizeof b;
	if (there) code = b[1] << 4 | b[2] >> 4;
	else changed = false;
	return there;
}

bool brightness_there(void) { return there; }
int brightness_code(void) { return code; }

int brightness_level(void)
{
	int best = 1;

	for (int i = 2; i <= BRIGHTNESS_MAX; i++) {
		const int d = code_of(i) - code, e = code_of(best) - code;
		if ((d < 0 ? -d : d) < (e < 0 ? -e : e)) best = i;
	}
	return best;
}

bool brightness_raw(int c)
{
	if (!there || c < 0 || c > 4095) return false;
	if (!send((const uint8_t[]){(uint8_t)(c >> 8), (uint8_t)c}, 2)) return false;   /* "fast write": the register only */
	code = c;
	changed = false;
	return true;
}

bool brightness_set(int level)
{
	if (level < 1 || level > BRIGHTNESS_MAX || !brightness_raw(code_of(level))) return false;
	changed = true;
	return true;
}

void brightness_save(void)
{
	if (!there || !changed) return;
	/* The register and the EEPROM. The DAC writes that by itself, up to 50 ms, also while the Pico restarts */
	if (send((const uint8_t[]){0x60, (uint8_t)(code >> 4), (uint8_t)(code << 4)}, 3)) changed = false;
}

#else   /* the SIDKick's bus has the pins (make sidkick) */

bool brightness_look(void) { return false; }
bool brightness_there(void) { return false; }
int brightness_level(void) { return 1; }
bool brightness_set(int level) { (void)level; return false; }
void brightness_save(void) {}
int brightness_code(void) { return 0; }
bool brightness_raw(int code) { (void)code; return false; }

#endif
