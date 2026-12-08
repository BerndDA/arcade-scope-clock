/*
 * A model of the SID's three envelope generators, from the register writes
 * alone: the firmware can't read the SID board (it is write-only), but the
 * Sound scene wants each voice's level. The same rates as the simulator's
 * SID emulation (js/sid-worklet.js). Integer only.
 */
#pragma once

#include <stdint.h>

struct sid_env {
	uint8_t regs[25];         /* as written */
	uint8_t level[3];         /* 0..255: what the scene shows */
	uint8_t state[3], gate[3];
	uint32_t acc[3];          /* cycles towards the next step */
};

void sid_env_reset(struct sid_env *e);
/* Time passes: cycles of the SID's clock */
void sid_env_run(struct sid_env *e, uint32_t cycles);
/* A register write (gates start attack or release) */
void sid_env_write(struct sid_env *e, uint8_t reg, uint8_t val);
