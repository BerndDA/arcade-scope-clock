/* For firmware/kart/src/picture.c in the browser: one list, which kart-glue.c hands to the page */
#pragma once
#include "scope.h"
struct scope_dl *beam_frame_begin(void);
static inline void beam_frame_publish(const struct scope_dl *dl) { (void)dl; }
/* the page's tube, not the one a firmware is built for */
extern float kart_gain[2];
#undef SCOPE_TUBE_GAIN_X
#undef SCOPE_TUBE_GAIN_Y
#define SCOPE_TUBE_GAIN_X kart_gain[0]
#define SCOPE_TUBE_GAIN_Y kart_gain[1]
#define printf(...) ((void)0)
