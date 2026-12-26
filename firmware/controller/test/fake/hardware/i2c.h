#include "../fake.h"
#include <stddef.h>
#define GPIO_FUNC_I2C 3
static inline void gpio_pull_up(uint p) { (void)p; }
/* brightness_test.c has the chip */
typedef struct { int n; } i2c_inst_t;
extern i2c_inst_t fake_i2c1;
#define i2c1 (&fake_i2c1)
unsigned i2c_init(i2c_inst_t *i, unsigned baud);
int i2c_write_timeout_us(i2c_inst_t *i, uint8_t addr, const uint8_t *src, size_t len, bool nostop, unsigned us);
int i2c_read_timeout_us(i2c_inst_t *i, uint8_t addr, uint8_t *dst, size_t len, bool nostop, unsigned us);
