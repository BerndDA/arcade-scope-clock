/*
 * The cards for the pad's screen (pad.h): each scene's (SID TUNES and WEB
 * RADIO send their own, with the tune or the station), the menu's, and
 * those of @cal and @letters.
 */
#include "cards.h"

#include <stdio.h>

#include "files.h"
#include "fill_card.h"
#include "mode.h"
#include "pad.h"
#include "roms.h"
#include "settings.h"
#include "sidkick_card.h"
#include "timesync.h"

/* What a C64 game is about, or why there is none. NULL: none of the cartridges */
static const char *about(const char *game, const char *text)
{
	if (!files_or_stick()) return "No server: make serve in firmware/controller on the Mac, and @server here.";
	if (!roms_known() || (game && roms_there(ROM_C64, game))) return text;   /* (not known yet: it will be there) */
	return "It isn't on the server. firmware/controller/README.md says how to get it there.";
}

/* The pad's screen: what the scene is and how to play it (pad.h). SID TUNES
 * and WEB RADIO send their own, with the tune or the station. */
void card_scene(enum scene s, bool attract)
{
	static const char *const wday[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
	static const char *const month[] = {"January", "February", "March", "April", "May", "June", "July",
	                                    "August", "September", "October", "November", "December"};
	const char *nav = "START: next scene   MENU or SELECT: the menu";

	if (s == SCENE_TUNES || s == SCENE_RADIO || ((s == SCENE_SNES || s == SCENE_MOD) && mode_there(s))) return;   /* their picture a second in, when it plays */
	if (s == SCENE_DIGITAL || s == SCENE_ANALOG || s == SCENE_CRAZY || s == SCENE_TRAILER || s == SCENE_GAMEBOY || s == SCENE_THRUST) pad_picture_none();   /* the time would stand still; GAME BOY and THRUST have no strokes */
	else pad_picture_later(0);   /* this frame's */
	pad_card_begin();
	switch (s) {
	case SCENE_TEST:
		pad_card_line('K', "SETUP");
		pad_card_line('T', "Test pattern");
		pad_card_line('X', "For setting up the scope or the tube: size, centre, focus and the circle's phase.");
		break;
	case SCENE_DIGITAL:
	case SCENE_ANALOG:
	case SCENE_CRAZY: {
		struct scope_time t;
		clock_now(&t);
		pad_card_line('K', "CLOCK");
		pad_card_line('T', s == SCENE_DIGITAL ? "Digital clock" : s == SCENE_ANALOG ? "Analog clock" : "Crazy clock");
		if (t.set) pad_card_line('S', "%s, %d %s %d", wday[t.wday % 7], t.day, month[(t.month + 11) % 12], t.year);
		else pad_card_line('S', "The time isn't known yet");
		pad_card_line('L', "Wi-Fi\t%s%s%s", settings.ssid[0] ? settings.ssid : "none (@wifi)", settings.ssid[0] ? ", " : "",
		              settings.ssid[0] ? timesync_state() : "");
		pad_card_line('L', "Hours\t%s", settings.h12 ? "12" : "24");
		if (s == SCENE_CRAZY) pad_card_line('H', "A: more trouble   LEFT / RIGHT: another visitor");
		break;
	}
	case SCENE_CORE_GUARD:
		pad_card_line('K', "GAME");
		pad_card_line('T', "CORE GUARD");
		pad_card_line('X', "A turret circles the core and shoots the rocks that fall in. Eight shield segments protect the core.");
		pad_card_line('H', "LEFT / RIGHT: circle the core   A or B: fire");
		break;
	case SCENE_RUNNER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "BEAM RUNNER");
		pad_card_line('X', "Run, jump, stomp what has no spines, grab the rings and reach the spinning exit. Eight levels, a boss in the last.");
		pad_card_line('H', "LEFT / RIGHT: run   A, B or UP: jump (hold it: higher)");
		break;
	case SCENE_RING_DIVER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "RING DIVER");
		pad_card_line('X', "A flight through a tunnel of rings: turn to the gap in each gate.");
		pad_card_line('H', "LEFT / RIGHT: turn in the tunnel");
		break;
	case SCENE_COMICS:
		pad_card_line('K', "COMICS");
		pad_card_line('T', "xkcd on the scope");
		if (comic_count()) pad_card_line('L', "Comics\t%d", comic_count());
		else pad_card_line('X', "%s", files_or_stick() ? "They come from the stick or the server." : "No comics: make serve and @server, or make comics.");
		pad_card_line('S', "by Randall Munroe, xkcd.com (CC BY-NC 2.5)");
		pad_card_line('H', "LEFT / RIGHT: the comic   A: the next page");
		break;
	case SCENE_WEATHER:   /* (once there is a forecast: its own card, with the picture) */
		pad_picture_none();
		pad_card_line('K', "WEATHER");
		pad_card_line('T', "Now and the next three days");
		pad_card_line('X', "From the server: make serve in firmware/controller on the Mac, with the place in server/weather.txt, and @server here.");
		pad_card_line('S', "Weather data by Open-Meteo.com (CC BY 4.0)");
		break;
	case SCENE_KIWI:
		pad_card_line('K', "ORACLE");
		pad_card_line('T', "KIWI DES SCHICKSALS");
		pad_card_line('X', "Ask the kiwi a question, then press A: it spins its seeds and answers.");
		pad_card_line('H', "A: ask the kiwi");
		break;
	case SCENE_GIANA:
		pad_card_line('K', "GAME");
		pad_card_line('T', "GIANA SISTERS");
		pad_card_line('X', "%s", about("GIANA", "The C64 game, on the clock's own C64. Giana runs, jumps and headbutts the blocks. At the title: A for one player, B for two, who pass the pad on."));
		pad_card_line('H', "LEFT / RIGHT: run   A or UP: jump   B: fire");
		break;
	case SCENE_BUBBLE:
		pad_card_line('K', "GAME");
		pad_card_line('T', "BUBBLE BOBBLE");
		pad_card_line('X', "%s", about("BUBBLE", "Level 1 of the C64 game. You are Fizz, a tiny dragon: catch the Jellies in bubbles, then burst them."));
		pad_card_line('H', "LEFT / RIGHT: run   A or UP: jump   B: blow a bubble");
		break;
	case SCENE_FROGGER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "FROGGER");
		pad_card_line('X', "%s", about("FROGGER", "The C64 game, on the clock's own C64. Bring five frogs over the road and the river into the bays. Mind the crocodile."));
		pad_card_line('H', "D-PAD: a press is a hop   A or B: up, too");
		break;
	case SCENE_BOULDER:
		pad_card_line('K', "GAME");
		pad_card_line('T', "BOULDER DASH");
		pad_card_line('X', "%s", about("BOULDER", "The C64 game, on the clock's own C64. Dig for enough diamonds, then find the exit. Boulders fall. At the title: left / right the cave, up / down the level, A starts."));
		pad_card_line('H', "D-PAD: dig   A + D-PAD: grab   B for a second: give up a life");
		pad_card_line('H', "VOLUME: zoom");
		break;
	case SCENE_THRUST:
		pad_card_line('K', "GAME");
		pad_card_line('T', "THRUST");
		pad_card_line('X', "%s", about("THRUST", "The C64 game, on the clock's own C64. Fly down, take fuel with the shield, lift the pod and carry it up into space. Mind the rock."));
		pad_card_line('H', "LEFT / RIGHT: turn   A or UP: thrust   B: fire");
		pad_card_line('H', "DOWN: shield and beam   A: start");
		break;
	case SCENE_VECTREX:
		pad_card_line('K', "GAME");
		pad_card_line('T', "VECTREX");
		if (roms_count(ROM_VECTREX)) pad_card_line('X', "%s on the clock's own Vectrex. Another cartridge: VECTREX in the menu, left / right.", roms_label(ROM_VECTREX));
		else pad_card_line('X', "%s", about(NULL, "The cartridges come from the stick or the server."));
		pad_card_line('H', "D-PAD: the joystick   SELECT VOLUME B A: buttons 1 2 3 4");
		pad_card_line('H', "START: next scene   MENU: the menu");
		pad_card_send();
		return;
	case SCENE_GAMEBOY:
		pad_card_line('K', "GAME");
		pad_card_line('T', "GAME BOY");
		if (roms_count(ROM_GAMEBOY)) {
			pad_card_line('S', "%s", roms_label(ROM_GAMEBOY));
			pad_card_line('X', "Without sound. Saved games are lost when you leave. Another cartridge: GAME BOY in the menu, left / right.");
		} else {
			pad_card_line('X', "%s", about(NULL, "The cartridges come from the stick or the server."));
		}
		pad_card_line('H', "D-PAD, A, B, SELECT, START: the Game Boy's   MENU: the menu");
		pad_card_send();
		return;
	case SCENE_SNES:   /* (with songs: its own card) */
		pad_card_line('K', "SNES TUNES");
		pad_card_line('T', "Not here");
		pad_card_line('X', "It needs a server (@server) and the SIDKick with the SNES' sound chip.");
		break;
	case SCENE_MOD:    /* (the same) */
		pad_card_line('K', "MOD TUNES");
		pad_card_line('T', "Not here");
		pad_card_line('X', "It needs a server (@server) with .mod files.");
		break;
	case SCENE_TRAILER:
		pad_card_line('K', "CINEMA");
		pad_card_line('T', "TRAILER");
		pad_card_line('X', "ORBY SURROUND 1.0: one orbit, three voices, all around you. 44 seconds; turn the volume up.");
		pad_card_line('H', "A: from the start");
		break;
	case SCENE_VIDEO:
		pad_card_line('K', "VIDEO");
		pad_card_line('T', "TV from the Mac");
		pad_card_line('X', "make ard or make zdf on the Mac starts it. While it plays the pad is off; it comes back when the video ends.");
		break;
	default:
		break;
	}
	if (s >= SCENE_CORE_GUARD && s <= SCENE_RING_DIVER && attract) pad_card_line('H', "A: start (it plays itself until then)");
	pad_card_line('H', "%s", nav);
	pad_card_send();
}

/* The menu on the pad's screen as well, the chosen line marked (E: its value
 * can be changed): every frame
 * while it is open, but only a change goes out (pad.h) */
void card_menu(void)
{
	struct scope_menu_line lines[MENU_LINES_MAX];
	const char *title;
	int sel, n = menu_lines(&title, lines, &sel);

	pad_card_begin();
	pad_card_line('K', "%s", title);
	for (int i = 0; i < n; i++) {
		const char *v = lines[i].value && *lines[i].value ? lines[i].value : "";
		pad_card_line(i != sel ? 'M' : lines[i].edit ? 'E' : 'N', "%s\t%s", lines[i].label, v);
	}
	pad_card_line('H', "UP / DOWN: choose   LEFT / RIGHT: change");
	pad_card_line('H', "%s", menu_own() ? "B: back   MENU or SELECT: the main menu" : "A: select   B: back   MENU or SELECT: close");
	pad_overlay_send();
}

/* @cal or CALIBRATE in the menu */
void card_cal(void)
{
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Calibrate");
	pad_card_line('X', "Up/down: SIZE, Y/X, PHASE or SETTLE; left/right change it. SIZE: the square's corners meet. "
	                   "Y/X: the circle touches the square. PHASE: the arcs from tick to tick. SETTLE: the small circles' "
	                   "gap. RV1, RV2: thin diagonals. START leaves.");
	pad_card_send();
}

/* @strokes */
void card_strokes(void)
{
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Strokes");
	pad_card_line('X', "OFF: every stroke a whole orbit. THIN 4: as text is drawn now. WINDOW: lines swung wider, lit only "
	                   "near their middle, where the beam is fastest. Left/right: the window's steps. Up/down: its "
	                   "brightness. START leaves.");
	pad_card_send();
}

/* @tilt */
void card_tilted(void)
{
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Tilted ellipses");
	pad_card_line('X', "Each orbit on its own phase of the cosine square wave. Right: WAIT on, the filter gets time to follow "
	                   "(dark orbits). Left: WAIT off, the orbits start skewed. Up/down: turning or standing. START leaves.");
	pad_card_send();
}

/* @sidkick: at each new phase */
void card_fill(void)
{
	const struct fill_view *const v = fill_look();
	char s[48];

	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "STORAGE");
	pad_card_line('T', "%s", v->phase == FILL_DONE ? "Done" : v->phase == FILL_FAILED ? "It didn't work" : "From the server");
	fill_line(s, sizeof s, v);
	if (v->phase >= FILL_DONE) pad_card_line('S', "%s", s);
	else pad_card_line('X', "What is new goes to the stick on the SIDKick. Don't switch anything off.");
	pad_card_send();
}

void card_sidkick(void)
{
	const struct sidkick_view *const v = sidkick_look();
	char s[32];

	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SIDKICK");
	pad_card_line('T', "%s", v->phase == SIDKICK_DONE ? "Done" : v->phase == SIDKICK_FAILED ? "It didn't work" : "New firmware");
	if (v->phase == SIDKICK_WRITES) pad_card_line('X', "%s goes into the SIDKick over the SID's bus. Don't switch anything off.", v->text);
	else if (v->phase == SIDKICK_FAILED) {
		sidkick_line(s, sizeof s, v);
		pad_card_line('S', "%s", s);
		if (v->self) pad_card_line('X', "Just once more: SIDKICK in SETTINGS, with make serve on the Mac.");
		else pad_card_line('X', "%s", v->whole & 1 ? "Just once more: make update in firmware/sidkick on the Mac." :
		              "Once more: make update in firmware/sidkick on the Mac. If it isn't heard any more: make flash there, over its USB.");
	} else if (v->phase == SIDKICK_DONE) pad_card_line('X', "The SIDKick starts anew.");
	else if (v->self) pad_card_line('X', "It comes from the clock's server.");
	else pad_card_line('X', "It comes from the Mac over USB: make update in firmware/sidkick.");
	pad_card_send();
}

/* @spiral */
void card_spirals(void)
{
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Spiral");
	pad_card_line('X', "Quarter ellipses: the DACs load four times an orbit, where an axis crosses zero. Little steps at "
	                   "the top, right, bottom or left: left/right move the loads earlier or later. Up/down: turns. "
	                   "START leaves.");
	pad_card_send();
}

/* @letters */
void card_letters(void)
{
	pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "SETUP");
	pad_card_line('T', "Letters");
	pad_card_line('X', "Left: as before. Right: short strokes on fewer passes of the list. Left/right: THIN off, 2, 3, 4, 6, 8. "
	                   "Up/down: the list padded with dark orbits, so the passes come slower (flicker). START leaves.");
	pad_card_send();
}
