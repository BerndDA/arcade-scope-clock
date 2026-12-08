/*
 * SID envelope model, see sid_env.h. A port of envStep() in the simulator's
 * js/sid-worklet.js, stepped in cycles instead of samples.
 */
#include "sid_env.h"

#include <string.h>

enum { ATTACK, DECAY, SUSTAIN, RELEASE };

/* Cycles per step at each rate setting */
static const uint16_t RATE[16] = { 9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251 };

/* Decay and release slow down as the level falls (the SID's exponential table) */
static uint32_t exp_mul(uint8_t e)
{
	return e >= 93 ? 1 : e >= 54 ? 2 : e >= 26 ? 4 : e >= 14 ? 8 : e >= 6 ? 16 : 30;
}

void sid_env_reset(struct sid_env *e)
{
	memset(e, 0, sizeof *e);
	for (int i = 0; i < 3; i++) {
		e->state[i] = RELEASE;
	}
}

static void run_voice(struct sid_env *e, int i, uint32_t cycles)
{
	uint8_t ad = e->regs[i * 7 + 5], sr = e->regs[i * 7 + 6];
	uint8_t sus = (uint8_t)((sr >> 4) * 17);

	if (e->state[i] == SUSTAIN) {
		if (e->level[i] > sus) {
			e->state[i] = DECAY;   /* sustain lowered: decay on to it */
		} else {
			e->acc[i] = 0;
			return;
		}
	}
	if (e->state[i] == RELEASE && e->level[i] == 0) {
		e->acc[i] = 0;
		return;
	}
	e->acc[i] += cycles;
	for (;;) {
		uint32_t period = e->state[i] == ATTACK ? RATE[ad >> 4]
				  : RATE[e->state[i] == DECAY ? ad & 15 : sr & 15] * exp_mul(e->level[i]);
		if (e->acc[i] < period) {
			return;
		}
		e->acc[i] -= period;
		if (e->state[i] == ATTACK) {
			if (++e->level[i] == 255) {
				e->state[i] = DECAY;
			}
		} else if (e->state[i] == DECAY) {
			if (e->level[i] > sus) {
				e->level[i]--;
			}
			if (e->level[i] <= sus) {
				e->state[i] = SUSTAIN;
				e->acc[i] = 0;
				return;
			}
		} else {
			if (e->level[i] > 0) {
				e->level[i]--;
			}
			if (e->level[i] == 0) {
				e->acc[i] = 0;
				return;
			}
		}
	}
}

void sid_env_run(struct sid_env *e, uint32_t cycles)
{
	for (int i = 0; i < 3; i++) {
		run_voice(e, i, cycles);
	}
}

void sid_env_write(struct sid_env *e, uint8_t reg, uint8_t val)
{
	if (reg > 0x18) {
		return;
	}
	e->regs[reg] = val;
	if (reg < 21 && reg % 7 == 4) {
		int i = reg / 7;
		uint8_t g = val & 1;
		if (g && !e->gate[i]) {
			e->state[i] = ATTACK;
		} else if (!g && e->gate[i]) {
			e->state[i] = RELEASE;
		}
		e->gate[i] = g;
	}
}
