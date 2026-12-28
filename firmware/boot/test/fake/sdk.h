/* The little of the Pico SDK and lwIP that src/main.c and src/load.c need, for boot_test.c */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "../../../controller/test/fake/fake.h"

#define XIP_BASE 0x10000000u
int rom_chain_image(uint8_t *work, size_t n, uint32_t base, uint32_t size);
void rom_reset_usb_boot(uint32_t a, uint32_t b);
static inline void gpio_init(uint p) { (void)p; }
static inline void gpio_set_dir(uint p, bool out) { (void)p; (void)out; }
static inline absolute_time_t get_absolute_time(void) { return time_us_64(); }
static inline uint32_t to_ms_since_boot(absolute_time_t t) { return (uint32_t)(t / 1000); }
void sleep_us(uint64_t us);
static inline void stdio_init_all(void) {}
static inline void watchdog_enable(uint32_t ms, bool pause) { (void)ms; (void)pause; }

enum { SHA256_BIG_ENDIAN };
typedef struct { uint32_t h; } pico_sha256_state_t;
typedef struct { uint8_t bytes[32]; } sha256_result_t;
static inline int pico_sha256_try_start(pico_sha256_state_t *s, int e, bool dma) { (void)e; (void)dma; s->h = 2166136261u; return 0; }
static inline void pico_sha256_update_blocking(pico_sha256_state_t *s, const uint8_t *d, size_t n) { while (n--) s->h = (s->h ^ *d++) * 16777619u; }
static inline void pico_sha256_finish(pico_sha256_state_t *s, sha256_result_t *r) { for (int i = 0; i < 32; i++) r->bytes[i] = (uint8_t)((s->h >> i % 4 * 8) + (unsigned)i); }

enum { CYW43_WL_GPIO_LED_PIN, CYW43_ITF_STA, CYW43_AUTH_WPA2_MIXED_PSK, CYW43_AUTH_OPEN, CYW43_LINK_UP = 3 };
extern int cyw43_state;
int cyw43_arch_init(void);
int cyw43_tcpip_link_status(int *s, int itf);
void cyw43_arch_poll(void);
static inline void cyw43_arch_gpio_put(int p, bool on) { (void)p; (void)on; }
static inline void cyw43_arch_disable_sta_mode(void) {}
static inline void cyw43_arch_enable_sta_mode(void) {}
void cyw43_arch_wifi_connect_async(const char *ssid, const char *pass, int auth);

typedef int err_t;
typedef uint16_t u16_t;
enum { ERR_OK, ERR_INPROGRESS = -5, ERR_CONN = -11 };
enum { IPADDR_TYPE_V4, TCP_WRITE_FLAG_COPY };
#define TCP_WND (16 * 1460)
typedef struct { uint32_t addr; } ip_addr_t;
#define ip_addr_set_ip4_u32(ip, a) ((ip)->addr = (a))
struct pbuf { struct pbuf *next; void *payload; u16_t len, tot_len; };
struct tcp_pcb;
void pbuf_free(struct pbuf *b);
struct tcp_pcb *tcp_new_ip_type(int t);
void tcp_arg(struct tcp_pcb *p, void *a);
void tcp_recv(struct tcp_pcb *p, err_t (*f)(void *, struct tcp_pcb *, struct pbuf *, err_t));
void tcp_err(struct tcp_pcb *p, void (*f)(void *, err_t));
void tcp_abort(struct tcp_pcb *p);
void tcp_recved(struct tcp_pcb *p, u16_t n);
err_t tcp_write(struct tcp_pcb *p, const void *d, u16_t n, int flags);
void tcp_output(struct tcp_pcb *p);
err_t tcp_connect(struct tcp_pcb *p, const ip_addr_t *ip, u16_t port, err_t (*f)(void *, struct tcp_pcb *, err_t));
err_t dns_gethostbyname(const char *host, ip_addr_t *ip, void (*f)(const char *, const ip_addr_t *, void *), void *arg);
