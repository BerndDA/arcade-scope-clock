/* The SID: the code of the SIDKick's own firmware (our fork of it, ../sidkick-pico/Source/reSID16), one chip, as a
 * sound source for our firmware. Its settings are those of firmware 0.31 as it comes */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void sidchip_start(bool is8580);                /* also: another model, everything from the beginning */
void sidchip_write(uint8_t adr, uint8_t val);   /* 0-0x18 */
void sidchip_run(int cycles);                   /* 1-8 of them in one step */
int16_t sidchip_sample(void);                   /* the average of all steps since the last one */
#ifdef __cplusplus
}
#endif
