/*
 * VIDEO: a picture from the Mac over Wi-Fi (firmware/scope-video/tools/play.js; make ard there
 * or here), drawn as filled rings or lines (vfill.h). UDP, port 5004. A frame comes as packets
 * of whole rings (or lines), each with the frame's header, little endian:
 *   "SVU1", u32 frame number, u32 when to show it (ms, the sender's clock),
 *   u16 rings, u16 steps, u16 first ring, u16 rings in this packet,
 *   u16 0: rings, 1: lines, u16 delay in ms (0: VIDEO_DELAY_MS), f32 x 3 (vfill.h: a, b, c),
 *   then the rings' bits.
 * The frames wait in a buffer and are shown that delay after the time the fastest packets take,
 * so packets that come late don't disturb the picture. VICE (../../vice, its resource ScopeVideo)
 * sends a short one, for games. A packet that never comes leaves its rings as they were in the
 * frame before.
 * "SVU?" is answered with "SVU!" when the scene is open, else "SVU-" (the Mac finds the clock
 * with a broadcast). "SVU." ends the stream. While frames come, a line of text with the
 * statistics goes back once a second.
 *
 * While it plays, the buffer lives in memory others don't need then: the display lists
 * (beam.c) and the C64's RAM (SID TUNES). So nothing may draw a list: ask video_playing().
 * The gamepad is off too: it shares the radio.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "scope.h"

#define VIDEO_UDP_PORT 5004
#define VIDEO_DELAY_MS 150   /* the sender sends its delay ahead: play.js this one */

/* After timesync_init() */
void video_init(void);
/* The scene comes and goes; leaving stops a running video and gives the memory back */
void video_enter(void);
void video_leave(void);

/* Main loop, every 20 ms in the scene: starts and stops the video. visible: false while the
 * menu is open. True once when a stream has ended (the scene goes back to the one before) */
bool video_update(bool visible);
/* Often while it plays: hands the next frame to the output when its time has come */
void video_show(void);
bool video_playing(void);
/* The scene without a stream: what to do */
void video_draw(struct scope_dl *dl);
/* Now and then: the last second's numbers, for the statistics on the console */
const char *video_stats(void);
