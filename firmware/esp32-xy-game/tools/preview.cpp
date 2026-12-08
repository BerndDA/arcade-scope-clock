// Host preview: runs the game in attract mode and writes what the scope would
// show after a number of frames as a PGM image, beam path included (no blanking).
//   make preview-bin   (or see the Makefile for the compiler line)
//   build-host/preview 600 out.pgm [test|logo|menu|runner|diver|digital|analog] [z]     z: with Z blanking
#include "draw.h"
#include "scene.h"
#include "logo.h"
#include "menu.h"
#include "clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// The clock faces show a fixed time: Tuesday 8 December 2026, 10:09:30
ClockTime clockNow() { return { 2026, 12, 8, 2, 10, 9, 30, 0, true }; }

static DisplayList dl;
static BeamPoint pts[DisplayList::MAX_OUT];
static float img[512][512];

int main(int argc, char **argv) {
  int frames = argc > 1 ? atoi(argv[1]) : 600;
  const char *out = argc > 2 ? argv[2] : "preview.pgm";
  bool test = argc > 3 && !strcmp(argv[3], "test"), logo = argc > 3 && !strcmp(argv[3], "logo");
  bool showMenu = argc > 3 && !strcmp(argv[3], "menu");
  Menu menu; menu.sel = 6;   // on HOUR, so the value arrows show
  MenuSettings ms = { 50, 2, 4, false, 10, 9, 8, 12, 2026, false, 0, true, true };
  for (int i = 3; i < argc; i++) if (!strcmp(argv[i], "z")) dl.settle = 3;   // Z blanking on
  scope_srand(1);
  bool run = false, diver = false, digital = false, analog = false;
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "runner")) run = true;
    if (!strcmp(argv[i], "diver")) diver = true;
    if (!strcmp(argv[i], "digital")) digital = true;
    if (!strcmp(argv[i], "analog")) analog = true;
  }
  static ScopeGame cg(core_guard_reset, core_guard_update, core_guard_draw);
  static ScopeGame rn(runner_reset, runner_update, runner_draw);
  static ScopeGame rd(ring_diver_reset, ring_diver_update, ring_diver_draw);
  static ClockFace dc(false), ac(true);
  Scene &g = digital ? (Scene &)dc : analog ? (Scene &)ac : run ? (Scene &)rn : diver ? (Scene &)rd : (Scene &)cg;
  g.reset(true);
  int n = 0, maxn = 0;
  for (int f = 0; f < frames; f++) {
    g.update(1.0f / 50, Input{});
    dl.begin();
    if (test) {
      dl.line(-1, -1, 1, -1); dl.line(1, -1, 1, 1); dl.line(1, 1, -1, 1); dl.line(-1, 1, -1, -1);
      dl.circle(0, 0, .5f); dl.circle(.75f, .75f, .1f, 0x0F); dl.text("XY TEST", 0, -.75f, .14f);
    } else if (logo) drawLogo(dl);
    else if (showMenu) menu.draw(dl, ms);
    else g.draw(dl);
    n = dl.finish(pts, DisplayList::MAX_OUT);
    if (dl.points > maxn) maxn = dl.points;
  }
  // The beam: each point is a dot, and the DAC slews to the next one in a
  // straight line, which leaves a faint trace.
  for (int i = 0; i < n; i++) {
    if (pts[i] & BEAM_DARK) continue;   // blanked: neither the dot nor the jump to it
    BeamPoint a = pts[i ? i - 1 : 0];
    float x0 = (a >> 8 & 255) * 2.0f, y0 = 511 - (a & 255) * 2.0f;
    float x1 = (pts[i] >> 8 & 255) * 2.0f, y1 = 511 - (pts[i] & 255) * 2.0f;
    int steps = (int)fmaxf(1, hypotf(x1 - x0, y1 - y0));
    for (int s = 0; s <= steps; s++) {
      int x = (int)(x0 + (x1 - x0) * s / steps), y = (int)(y0 + (y1 - y0) * s / steps);
      if (x >= 0 && x < 512 && y >= 0 && y < 512) img[y][x] += s == steps ? beamCount(pts[i]) : steps > 3 ? .06f : .3f;
    }
  }
  FILE *fp = fopen(out, "wb");
  fprintf(fp, "P5 512 512 255\n");
  for (int y = 0; y < 512; y++) for (int x = 0; x < 512; x++) {
    float v = 0;   // a little blur, like the spot
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
      int yy = y + dy, xx = x + dx;
      if (yy >= 0 && yy < 512 && xx >= 0 && xx < 512) v += img[yy][xx] * (dx || dy ? .5f : 1);
    }
    fputc((int)fminf(255, v * 120), fp);
  }
  fclose(fp);
  printf("%d points (%d entries) in the last frame (max %d): %.1f ms per pass at 1 us per point\n", dl.points, n, maxn, dl.points / 1000.0);
  return 0;
}
