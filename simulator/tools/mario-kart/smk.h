/*
 * Super Mario Kart in LakeSnes (build/snes/lakesnes, unchanged) with the DSP-1: the cartridge, a frame, and what
 * the game told its maths chip.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The DSP-1's "parameter" command, the camera: in, the point looked at x, y, z, its distance to the eye, the
 * distance eye to screen, the azimuth and the zenith angle (65536 a turn); out, the horizon and the centre */
struct smk_camera { int16_t in[7], out[4]; };
/* Its "project" command: in x, y, z on the track; out h, v on the screen and the size (256: 1:1) */
struct smk_point { uint32_t camera; int16_t in[3], out[3]; };
#define SMK_CAMERAS 8
#define SMK_POINTS 128
struct smk_dsp {
	uint32_t count[64], cameras, points;   /* counting on */
	struct smk_camera camera[SMK_CAMERAS];
	struct smk_point point[SMK_POINTS];
};
const struct smk_dsp *smk_dsp(void);

void smk_dsp_reset(void);
uint8_t smk_dsp_status(void);
uint8_t smk_dsp_read(void);
void smk_dsp_write(uint8_t v);

#ifdef __cplusplus
}
#endif
