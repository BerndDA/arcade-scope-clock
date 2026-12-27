/* The little of the Pico SDK that sid_bus.c and snes_tunes.c need, with a clock of its own (test/snes_test.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef unsigned uint;
typedef uint64_t absolute_time_t;
typedef volatile uint32_t spin_lock_t;
#define __not_in_flash_func(f) f
#define __not_in_flash(group)
#ifndef __no_inline_not_in_flash_func
#define __no_inline_not_in_flash_func(f) f
#endif
#define GPIO_FUNC_PWM 0
#define GPIO_OUT 1
#define clk_sys 0
#define PICO_HIGHEST_IRQ_PRIORITY 0
#define PICO_DEFAULT_IRQ_PRIORITY 0x80
extern uint64_t fake_us;
uint64_t time_us_64(void);
static inline uint32_t time_us_32(void) { return (uint32_t)time_us_64(); }
static inline absolute_time_t from_us_since_boot(uint64_t us) { return us; }
void busy_wait_at_least_cycles(uint32_t n);
void busy_wait_us(uint64_t us);
void gpio_put(uint pin, bool v);
void gpio_put_masked(uint32_t mask, uint32_t v);
static inline void gpio_init_mask(uint32_t m) { (void)m; }
static inline void gpio_set_dir_out_masked(uint32_t m) { (void)m; }
static inline void gpio_set_function(uint p, int f) { (void)p; (void)f; }
static inline uint pwm_gpio_to_slice_num(uint p) { return p; }
static inline void pwm_set_clkdiv_int_frac(uint s, uint8_t i, uint8_t f) { (void)s; (void)i; (void)f; }
static inline void pwm_set_wrap(uint s, uint16_t w) { (void)s; (void)w; }
static inline void pwm_set_gpio_level(uint p, uint16_t l) { (void)p; (void)l; }
static inline void pwm_set_enabled(uint s, bool e) { (void)s; (void)e; }
static inline uint32_t clock_get_hz(int c) { (void)c; return 150000000; }
static inline int spin_lock_claim_unused(bool r) { (void)r; return 0; }
static inline spin_lock_t *spin_lock_init(uint n) { static spin_lock_t l; (void)n; return &l; }
uint32_t spin_lock_blocking(spin_lock_t *l);
void spin_unlock(spin_lock_t *l, uint32_t s);
int hardware_alarm_claim_unused(bool r);
void hardware_alarm_set_callback(uint n, void (*f)(uint));
bool hardware_alarm_set_target(uint n, absolute_time_t t);       /* true: missed */
void hardware_alarm_cancel(uint n);
static inline uint hardware_alarm_get_irq_num(uint n) { return n; }
static inline void irq_set_enabled(uint n, bool e) { (void)n; (void)e; }
static inline void irq_set_priority(uint n, uint8_t p) { (void)n; (void)p; }
