/* A gamepad for smk_play, see smkpad.h */
#include "smkpad.h"

#include <stdio.h>
#include <string.h>

enum { B = 1, Y = 2, SELECT = 4, START = 8, UP = 0x10, DOWN = 0x20, LEFT = 0x40, RIGHT = 0x80, A = 0x100, X = 0x200, L = 0x400, R = 0x800 };
#define OURS "Scope Clock Pad"
#define FAR 16000   /* half way */

static SDL_GameController *known;
static SDL_Joystick *ours;

void pad_event(const SDL_Event *e)
{
	if (e->type == SDL_JOYDEVICEADDED && !known && !ours) {
		const char *name = SDL_JoystickNameForIndex(e->jdevice.which);
		if (name && strstr(name, OURS)) ours = SDL_JoystickOpen(e->jdevice.which);
		else if (SDL_IsGameController(e->jdevice.which)) known = SDL_GameControllerOpen(e->jdevice.which);
		fprintf(stderr, "gamepad: %s%s\n", name ? name : "without a name", ours || known ? "" : ": not used, its buttons are unknown");
	} else if (e->type == SDL_JOYDEVICEREMOVED) {
		if (ours && e->jdevice.which == SDL_JoystickInstanceID(ours)) {
			SDL_JoystickClose(ours);
			ours = NULL;
		} else if (known && e->jdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(known))) {
			SDL_GameControllerClose(known);
			known = NULL;
		} else return;
		fprintf(stderr, "gamepad: gone\n");
	}
}

static unsigned axes(int x, int y) { return (x < -FAR ? LEFT : x > FAR ? RIGHT : 0) | (y < -FAR ? UP : y > FAR ? DOWN : 0); }

unsigned pad_buttons(bool race, bool item)
{
	unsigned b = 0;

	if (ours) {   /* A, B, Select, Start, Menu, Volume */
		static const unsigned drive[6] = {B, R, SELECT, START, A, Y}, menu[6] = {B, X, SELECT, START, 0, 0};
		b = axes(SDL_JoystickGetAxis(ours, 0), SDL_JoystickGetAxis(ours, 1));
		if (race && b & UP && item) b = (b & ~(unsigned)UP) | A;   /* without up: with it the game throws forward */
		if (race && b & DOWN) b |= Y;
		for (int i = 0; i < 6; i++) if (SDL_JoystickGetButton(ours, i)) b |= (race ? drive : menu)[i];
	} else if (known) {   /* by place, as on the SNES */
		static const struct { SDL_GameControllerButton from; unsigned to; } map[] = {
			{SDL_CONTROLLER_BUTTON_A, B}, {SDL_CONTROLLER_BUTTON_B, A}, {SDL_CONTROLLER_BUTTON_X, Y}, {SDL_CONTROLLER_BUTTON_Y, X},
			{SDL_CONTROLLER_BUTTON_BACK, SELECT}, {SDL_CONTROLLER_BUTTON_START, START}, {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, L},
			{SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, R}, {SDL_CONTROLLER_BUTTON_DPAD_UP, UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, DOWN},
			{SDL_CONTROLLER_BUTTON_DPAD_LEFT, LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, RIGHT},
		};
		b = axes(SDL_GameControllerGetAxis(known, SDL_CONTROLLER_AXIS_LEFTX), SDL_GameControllerGetAxis(known, SDL_CONTROLLER_AXIS_LEFTY));
		for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) if (SDL_GameControllerGetButton(known, map[i].from)) b |= map[i].to;
	}
	return b;
}
