/*
 * The gamepad (../controller/src/system/pad.c, over Bluetooth) as Wolfenstein's keys: README.md has them. A button
 * keeps the key it had when it went down, so a menu opening meanwhile leaves none stuck. GPL-2.0, as Intenseflow.
 */
#include "keys.h"

#include <stdint.h>

#include "SDL_keys.h"
#include "lean_game.h"
#include "pad.h"
#include "picture.h"
#include "pico/time.h"

#define STRAFE_MS 200           /* B held: walk sideways */
#define DETAIL_MS 500           /* VOLUME held: how far away one sees what is on the walls */

enum { LEFT, RIGHT, UP, DOWN, A, B, SELECT, START, MENU, BUTTONS };
static bool run;
bool keys_run(void) { return run; }

/* The menus take Control for yes and Escape for no */
static int key_for(int b, bool level)
{
    switch (b) {
    case LEFT: return SDLK_LEFT;
    case RIGHT: return SDLK_RIGHT;
    case UP: return SDLK_UP;
    case DOWN: return SDLK_DOWN;
    case A: return SDLK_LCTRL;
    case B: return level ? SDLK_SPACE : SDLK_ESCAPE;
    case SELECT: return level ? SDLK_PAGEUP : 0;        /* the next weapon: shapes.cpp */
    case START: return level ? SDLK_P : SDLK_RETURN;    /* pause */
    default: return SDLK_ESCAPE;
    }
}

void keys_poll(bool level)
{
    static int held[BUTTONS];
    static bool was[BUTTONS], volume, strafe;
    static uint32_t b_since, v_since;
    static bool v_done;
    const struct pad_state p = pad_get();
    const bool is[BUTTONS] = { p.left, p.right, p.up, p.down, p.buttons & PAD_A, p.buttons & PAD_B, p.buttons & PAD_SELECT, p.buttons & PAD_START, p.buttons & PAD_MENU };
    const uint32_t now = to_ms_since_boot(get_absolute_time());

    for (int i = 0; i < BUTTONS; i++) {
        if (is[i] == was[i]) continue;
        was[i] = is[i];
        if (is[i]) { held[i] = key_for(i, level); if (i == B) b_since = now; }
        if (held[i]) lean_key(held[i], is[i]);
    }
    const bool sideways = is[B] && held[B] == SDLK_SPACE && now - b_since > STRAFE_MS;
    if (sideways != strafe) { strafe = sideways; lean_key(SDLK_LALT, strafe); }
    const bool v = p.buttons & PAD_VOLUME;
    if (v && !volume) { v_since = now; v_done = false; }
    if (v && !v_done && level && now - v_since > DETAIL_MS) { v_done = true; picture_detail(); }
    if (!v && volume && !v_done) { run = !run; lean_key(SDLK_LSHIFT, run); }
    volume = v;
}
