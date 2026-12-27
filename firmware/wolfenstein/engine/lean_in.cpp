/*
 * The engine's keys (id_in.cpp) without SDL: the platform calls lean_key(). No mouse, no joystick; the gamepad comes
 * as keys. GPL-2.0, as Intenseflow.
 */
#include "wl_def.h"
#undef abs

#include "lean_game.h"

boolean MousePresent, grabmouse;
volatile boolean Paused;
volatile char LastASCII;
ScanCode LastScan;
int JoyNumButtons;
std::unordered_map<ScanCode, boolean> Keyboard;

extern "C" void lean_key(int key, bool down)
{
    if (key <= 0 || key > 255) return;
    if (down) {
        LastScan = key;
        if (key < 127) LastASCII = (char)key;
    }
    Keyboard[key] = down;
}

void IN_Startup(void) { IN_ClearKeysDown(); }
void IN_Shutdown(void) {}
void IN_ClearKeysDown(void) { LastScan = sc_None; LastASCII = key_None; Keyboard.clear(); }
void IN_ProcessEvents(void) { lean_poll(); }
void IN_WaitAndProcessEvents(void) { SDL_Delay(5); lean_poll(); }
void IN_UpdateGrab(void) {}
int IN_MouseButtons(void) { return 0; }
Uint32 GetRelativeMouseState(int *x, int *y) { *x = *y = 0; return 0; }
boolean IN_JoyPresent(void) { return false; }
int IN_JoyButtons(void) { return 0; }
void IN_GetJoyDelta(int *x, int *y) { *x = *y = 0; }
void IN_GetJoyFineDelta(int *x, int *y) { *x = *y = 0; }

void IN_ReadControl(int player, ControlInfo *c)
{
    static const Direction dirs[9] = { dir_NorthWest, dir_North, dir_NorthEast, dir_West, dir_None, dir_East, dir_SouthWest, dir_South, dir_SouthEast };

    (void)player;
    IN_ProcessEvents();
    const Motion y = Keyboard[sc_UpArrow] ? motion_Up : Keyboard[sc_DownArrow] ? motion_Down : motion_None;
    const Motion x = Keyboard[sc_LeftArrow] ? motion_Left : Keyboard[sc_RightArrow] ? motion_Right : motion_None;
    *c = {};
    c->x = (short)(x * 127); c->xaxis = x;
    c->y = (short)(y * 127); c->yaxis = y;
    c->button0 = Keyboard[sc_Control];
    c->button1 = Keyboard[sc_Alt];
    c->dir = dirs[(y + 1) * 3 + x + 1];
}

ScanCode IN_WaitForKey(void)
{
    ScanCode k;

    while (!(k = LastScan)) IN_WaitAndProcessEvents();
    LastScan = 0;
    return k;
}
char IN_WaitForASCII(void)
{
    char c;

    while (!(c = LastASCII)) IN_WaitAndProcessEvents();
    LastASCII = 0;
    return c;
}

void IN_StartAck(void) { IN_ProcessEvents(); IN_ClearKeysDown(); }
boolean IN_CheckAck(void) { IN_ProcessEvents(); return LastScan != 0; }
void IN_Ack(void)
{
    IN_StartAck();
    do IN_WaitAndProcessEvents(); while (!IN_CheckAck());
}
boolean IN_UserInput(longword delay)
{
    const longword since = GetTimeCount();

    IN_StartAck();
    do {
        if (IN_CheckAck()) return true;
        SDL_Delay(5);
    } while (GetTimeCount() - since < delay);
    return false;
}

/* wl_menu.cpp's names of keys, for a menu that is grey here */
void US_SetScanNames(void) {}
const char *IN_GetScanName(ScanCode k) { (void)k; return "?"; }
