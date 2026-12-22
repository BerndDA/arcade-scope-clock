/*
 * The gamepad (../controller/src/system/pad.c, over Bluetooth) as Doom's keys: README.md has them. A button keeps
 * the key it had when it went down, so a menu opening meanwhile leaves none stuck. GPL-2.0-or-later, as Doom.
 */
#include "keys.h"

#include <stdint.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "m_controls.h"

#include "pad.h"
#include "pico/time.h"

#define NEXT_WEAPON 0xf0
#define STRAFE_MS 200           /* B held: walk sideways */

extern int messageToPrint;

static struct { unsigned char key, down; } queue[32];
static unsigned put, got;

void keys_press(unsigned char key, int down)
{
    if (key && put - got < 32) { queue[put % 32].key = key; queue[put++ % 32].down = (unsigned char)down; }
}

int DG_GetKey(int *down, unsigned char *key)
{
    if (got == put) return 0;
    *down = queue[got % 32].down;
    *key = queue[got++ % 32].key;
    return 1;
}

enum { LEFT, RIGHT, UP, DOWN, A, B, SELECT, START, MENU, BUTTONS };

static unsigned char key_for(int b)
{
    const boolean menu = menuactive || messageToPrint;

    switch (b) {
    case LEFT: return KEY_LEFTARROW;
    case RIGHT: return KEY_RIGHTARROW;
    case UP: return KEY_UPARROW;
    case DOWN: return KEY_DOWNARROW;
    case A: return messageToPrint ? 'y' : menu ? KEY_ENTER : KEY_FIRE;
    case B: return messageToPrint ? 'n' : menu ? KEY_BACKSPACE : KEY_USE;
    case SELECT: return menu ? 0 : NEXT_WEAPON;
    case START: return messageToPrint ? 'y' : menu ? KEY_ENTER : KEY_TAB;
    default: return KEY_ESCAPE;
    }
}

void keys_poll(void)
{
    static unsigned char held[BUTTONS];
    static boolean was[BUTTONS], volume, run, strafe;
    static uint32_t b_since;
    const struct pad_state p = pad_get();
    const boolean is[BUTTONS] = { p.left, p.right, p.up, p.down, p.buttons & PAD_A, p.buttons & PAD_B, p.buttons & PAD_SELECT, p.buttons & PAD_START, p.buttons & PAD_MENU };
    const uint32_t now = to_ms_since_boot(get_absolute_time());

    key_nextweapon = NEXT_WEAPON;
    for (int i = 0; i < BUTTONS; i++) {
        if (!is[i] == !was[i]) continue;
        was[i] = is[i];
        if (is[i]) { held[i] = key_for(i); if (i == B) b_since = now; }
        keys_press(held[i], is[i] != 0);
    }
    const boolean sideways = is[B] && held[B] == KEY_USE && now - b_since > STRAFE_MS;
    if (sideways != strafe) { strafe = sideways; keys_press(KEY_LALT, strafe); }
    const boolean v = (p.buttons & PAD_VOLUME) != 0;
    if (v && !volume) { run = !run; keys_press(KEY_RSHIFT, run); }
    volume = v;
}
