/* sidchip.h; after updateConfiguration() and averageReSID() in ../sidkick-pico/Source/reSIDWrapper.cc */
#include "sidchip.h"

#include <new>

#include "pico/stdlib.h"
#include "reSID16/sid.h"

/* Of its 20 curves of the 6581's filter (80 KB) only the first, the one it comes with */
#define volatile
#define const constexpr
#undef __in_flash
#define __in_flash(x)
namespace all {
#include "filterLUTs.h"
}
#undef volatile
#undef const
struct curve { signed short at[2048]; };
static constexpr curve first_curve()
{
	curve c{};
	for (int i = 0; i < 2048; i++) c.at[i] = all::filterLUT6581[i];
	return c;
}
static constexpr curve curve6581 = first_curve();

static SID16 sid;
static int32_t sum, count;

void sidchip_start(bool is8580)
{
	sid.~SID16();           /* its reset() leaves the oscillators and the filters' state as they are */
	new (&sid) SID16();
	sid.reset();
	sid.set_chip_model(is8580 ? MOS8580 : MOS6581);
	sid.input(is8580 ? -256 : 0);
	sid.set_sampling_parameters(985248, SAMPLE_INTERPOLATE, 44100);
	sid.extfilt.setCutoffFrequencies(10, (160 + 10) * 100);
	sid.enable_external_filter(true);
	if (is8580) sid.filter.set8580FilterCoeffs(0, (52 + 10) * 100);
	else sid.filter.set6581FilterCoeffs(curve6581.at, 220, (170 + 10) * 100, 0);
	sum = count = 0;
}

void __not_in_flash_func(sidchip_write)(uint8_t adr, uint8_t val) { sid.write(adr, val); }

void __not_in_flash_func(sidchip_run)(int cycles)
{
	sid.clock(cycles);
	sum += sid.output();
	count++;
}

int16_t __not_in_flash_func(sidchip_sample)(void)
{
	const int32_t s = (sum + sid.output()) / (count + 1) / SID16::OUTPUT_SCALE;
	sum = count = 0;
	return (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
}
