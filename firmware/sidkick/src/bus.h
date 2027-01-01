/* The writes of the SID's bus, each with its time: PIO, an interrupt, a ring */
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct bus_write { uint32_t us; uint8_t adr, val; };
void bus_start(void);
void bus_clock(void);                           /* clk_sys has changed */
bool bus_take(struct bus_write *w);             /* the next one, if there is one; one reader */
struct bus_stats { uint32_t writes, reads, lost, late; };       /* reads: R/W was high; lost: the ring was full; late: the FIFO was */
struct bus_stats bus_stats(void);
