/* sidbench.h */
#include "sidbench.h"

#include "pico/stdlib.h"
#include "sidchip.h"

uint32_t __not_in_flash_func(sidbench)(const struct sidbench_write *w, int n, int parts, bool is8580, int step, int32_t *sums, uint32_t (*now)(void))
{
	const struct sidbench_write *const end = w + n;
	uint32_t at = 0, next = n ? w->after : UINT32_MAX, most = 0;

	sidchip_start(is8580);
	for (int p = 0; p < parts; p++) {
		const uint32_t from = now ? now() : 0;
		int32_t sum = 0;
		for (int i = 1; i <= SIDBENCH_PART; i++) {
			const uint32_t to = (uint32_t)((uint64_t)(uint32_t)(p * SIDBENCH_PART + i) * SIDBENCH_HZ / SIDBENCH_RATE);
			while (at < to) {
				while (next <= at) {
					if (w->adr != 0xff) sidchip_write(w->adr, w->val);
					next = ++w < end ? next + w->after : UINT32_MAX;
				}
				uint32_t t = at + (uint32_t)step;
				if (t > to) t = to;
				if (t > next) t = next;
				sidchip_run((int)(t - at));
				at = t;
			}
			sum += sidchip_sample();
		}
		sums[p] = sum;
		if (now) { const uint32_t took = now() - from; if (took > most) most = took; }
	}
	return most;
}
