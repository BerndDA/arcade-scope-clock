/*
 * The cartridge's maths chip (DSP-1): bsnes' emulation of it (build/snes/dsp1, unchanged, GPL-3.0; so is a
 * program with it), behind three C functions, and a note of what the game asked it for.
 */
#include <cstdint>
#include <cstring>

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
typedef int32_t int32;
struct serializer;
#define private public   /* the command under way: smk.h's camera */
#include "dsp1emu.hpp"
#undef private
#define DSP1_CPP
#include "dsp1emu.cpp"

#include "smk.h"

static Dsp1 chip;
static struct smk_dsp heard;

extern "C" {
const struct smk_dsp *smk_dsp(void) { return &heard; }
void smk_dsp_reset(void) { chip.reset(); memset(&heard, 0, sizeof heard); }
uint8_t smk_dsp_status(void) { return chip.getSr(); }
uint8_t smk_dsp_read(void) { return chip.getDr(); }
void smk_dsp_write(uint8_t v)
{
	const bool last = chip.mFsmMajorState == Dsp1::READ_DATA && (chip.mSr & Dsp1::DRS) &&
	                  chip.mDataCounter + 1u >= Dsp1::mCommandTable[chip.mCommand].reads;
	chip.setDr(v);
	if (!last) return;
	heard.count[chip.mCommand & 0x3F]++;
	if ((chip.mCommand & 0x0F) == 0x02) {   /* the camera */
		struct smk_camera *c = &heard.camera[heard.cameras++ % SMK_CAMERAS];
		memcpy(c->in, chip.mReadBuffer, sizeof c->in);
		memcpy(c->out, chip.mWriteBuffer, sizeof c->out);
	} else if ((chip.mCommand & 0x0F) == 0x06) {   /* a point to the screen */
		struct smk_point *p = &heard.point[heard.points++ % SMK_POINTS];
		p->camera = heard.cameras;
		memcpy(p->in, chip.mReadBuffer, sizeof p->in);
		memcpy(p->out, chip.mWriteBuffer, sizeof p->out);
	}
}
}
