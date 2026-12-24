#pragma once
#include <stdint.h>
#define CFG_TUD_CDC_TX_BUFSIZE 16384
uint32_t tud_cdc_write_available(void);
