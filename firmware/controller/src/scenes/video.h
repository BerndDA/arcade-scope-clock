/*
 * VIDEO: a picture from the Mac over Wi-Fi (tools/play.js; make ard), drawn as filled rings or lines (vfill.h). UDP, port 5004. A frame comes as packets
 * of whole rings (or lines), each with the frame's header, little endian:
 *   "SVU1", u32 frame number, u32 when to show it (ms, the sender's clock),
 *   u16 rings, u16 steps, u16 first ring, u16 rings in this packet,
 *   u16 0: rings, 1: lines, u16 delay in ms (0: VIDEO_DELAY_MS), f32 x 3 (vfill.h: a, b, c),
 *   then the rings' bits.
 * The frames wait in a buffer and are shown that delay after the time the fastest packets take,
 * so packets that come late don't disturb the picture. VICE (../../vice, its resource ScopeVideo)
 * sends a short one, for games. A packet that never comes leaves its rings as they were in the
 * frame before.
 * Or shapes instead of a picture (VICE, a game drawn as lines: its ScopeVideoMode 2), in the same
 * way: "SVS1", u32 frame number, u32 when to show it, u16 shapes, u16 first shape, u16 shapes in
 * this packet, u16 delay in ms, u16 beam time per length (scope_dl's bright, 1/16), then 10 bytes a
 * shape: u8 0 a line, 1 an ellipse (+ 0x80: dim, the background), u8 the ellipse's octants, i16 x 4 in 1/8192 picture units (a
 * line's ends x1 y1 x2 y2; an ellipse's centre and half axes); at most 1024 shapes a frame, and
 * 6 frames wait in the buffer, so a sender keeps its delay to fewer frames than that. A frame with
 * a shape missing is left out. The sender may change between the two at any time.
 * Sound with a picture: "SVA1", u32 the first sample's number in the stream, u32 when the sender
 * shows it (ms, as a frame's), u16 samples, u16 0, u32 the rate in Hz, then the samples, unsigned
 * 8 bits, mono. They play on the SID (the SIDKick's DAC mode, digi_play.h) at the picture's time:
 * a 16 KB ring of their own. A little faster or slower (at most 1 %)
 * keeps them in step; more than 60 ms off, they jump. A lost packet is silence.
 * "SVU?" is answered with "SVU!" when the scene is open, else "SVU-" (the Mac finds the clock
 * with a broadcast); then the clock opens the scene (video_called), if the sender is new or was
 * quiet for 3 s: one that goes on sending after the scene was left doesn't call it back. "SVU." ends the stream. While frames come, a line of text with the
 * statistics goes back once a second.
 *
 * While it plays, the buffer lives in memory others don't need then: the display lists
 * (beam.c) and the C64's RAM (SID TUNES). So nothing may draw a list: ask video_playing().
 * The gamepad is off too: it shares the radio.
 * Shapes are drawn into a list by the main loop when video_show() says so, and only use the C64's
 * RAM. The gamepad sleeps then too: its search for the pad would delay the frames by a second.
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
/* Often while it plays: hands the next frame to the output when its time has come. True: shapes,
 * to be drawn now with video_shapes_draw() and published */
bool video_show(void);
void video_shapes_draw(struct scope_dl *dl);
bool video_playing(void);
/* A sender asked for the scene while it was closed: true once. The main loop opens it */
bool video_called(void);
/* The scene without a stream: what to do */
void video_draw(struct scope_dl *dl);
/* Now and then: the last second's numbers, for the statistics on the console */
const char *video_stats(void);
