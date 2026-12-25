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
 * this packet, u16 delay in ms, u16 beam time per length (scope_dl's bright, 1/16; + 0x8000: a wide
 * picture, 1.3 x 1.04 units to each side for a scope's 10 x 8 cm, not cut to the round tube there), then 10 bytes a
 * shape: u8 0 a line, 1 an ellipse (+ 0x80: dim, the background; its short lines, too, scope_dl_window_short), u8 the ellipse's octants, i16 x 4 in 1/8192 picture units (a
 * line's ends x1 y1 x2 y2; an ellipse's centre and half axes); at most 1024 shapes a frame, and
 * 9 frames wait in the buffer, so a sender keeps its delay to fewer frames than that. A frame with
 * a shape missing is left out. The sender may change between the two at any time.
 * Sound with either: "SVA1", u32 the first sample's number in the stream, u32 when the sender
 * shows it (ms, as a frame's), u16 samples, u16 0, u32 the rate in Hz, then the samples, unsigned
 * 8 bits, mono. They play on the SID (the SIDKick's DAC mode, digi_play.h) at the picture's time:
 * a 16 KB ring of their own. A little faster or slower (at most 1 %)
 * keeps them in step; more than 60 ms off, they jump. A lost packet is silence; one may bring
 * the last samples again. The game's sender (Super Mario Kart, SOUND=pcm) does.
 * Or writes to the SID, with shapes or pictures (Super Mario Kart: simulator/tools/mario-kart): "SVR1", u32 the first
 * write's number in the stream, u32 a time (ms, as a frame's when to show it), u16 writes, u8 the chip (0 6581, 1 8580; for the
 * setting AUTO), 5 bytes 0, then 4 bytes a write: u16 when, in 10 us after that time, u8 register, u8 value, for a SID at
 * 1 MHz. A packet should bring the last ones again: the clock leaves out the numbers it had, so a lost packet does
 * no harm. No packet for 0.4 s: silence. Not together with "SVA1".
 * "SVU?" is answered with "SVU!" when the scene is open, else "SVU-" (the Mac finds the clock
 * with a broadcast), and what this firmware takes: "SVU! scope clock, sid, pcm, wide" (pcm: "SVA1" with shapes, too; wide: it is set to a scope); then the clock opens the scene (video_called), if the sender is new or was
 * quiet for 3 s: one that goes on sending after the scene was left doesn't call it back. "SVU." ends the stream. While frames come, a line of text with the
 * statistics goes back once a second.
 *
 * While it plays, the buffer is in the modes' shared RAM (mode.h) and in the display lists'
 * (beam.c). So nothing may draw a list: ask video_playing().
 * The gamepad is off too: it shares the radio.
 * Shapes are drawn into a list by the main loop when video_show() says so, and only use the
 * shared RAM. The gamepad sleeps then too: its search for the pad would delay the frames by a second.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mode.h"
#include "scope.h"

#define VIDEO_UDP_PORT 5004
#define VIDEO_DELAY_MS 150   /* the sender sends its delay ahead: play.js this one */

/* After timesync_init() */
void video_init(void);
/* Without a stream it draws what to do. The menu and leaving stop a running video */
extern const struct mode video_mode;
/* A stream has ended: true once. The main loop goes back to the scene before */
bool video_over(void);
/* Often while it plays: hands the next frame to the output when its time has come. True: shapes,
 * to be drawn now with video_shapes_draw() and published */
bool video_show(void);
void video_shapes_draw(struct scope_dl *dl);
bool video_playing(void);
/* A filled picture's (vfill.h) edge, by the settings: also for GAME BOY and THRUST */
struct vframe;
void video_edge(struct vframe *f);
/* A sender asked for the scene while it was closed: true once. The main loop opens it */
bool video_called(void);
