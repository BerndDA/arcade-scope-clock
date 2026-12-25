/*
 * Super Mario World to play on the Mac: the game in a window, with its sound; its picture as strokes to stdout, in the
 * packets the clock sends its viewer page (firmware/controller/src/system/viewer.h), for play.js. As F-Zero's (fz_play.c).
 * smw_play ROM SRAM [--to=FRAME KEYS ...]: SRAM, the cartridge's battery memory, kept there; --to: at full speed to that
 * frame, with these keys on the way (smwway.h). SMW_SECONDS: ends after so many.
 */
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL.h>

#include "clock.h"
#include "smwlines.h"
#include "scope.h"
#include "ppu.h"
#include "smkpad.h"
#include "smwway.h"
#include "snes.h"

#define FPS 60.0988
#define RATE 48000

static uint8_t rom[1 << 20], pix[512 * 480 * 4], sram[0x2000];
static Snes *snes;
static struct scope_dl dl;

/* ---- To the page: a packet, its bytes escaped as viewer.c does; dropped if nobody takes them */
static uint8_t pkt[2 * (16 * SCOPE_DL_MAX + 32)];
static size_t np;
static void esc(uint8_t b)
{
	if (b >= 0xFD) { pkt[np++] = 0xFD; b = (uint8_t)(b - 0xFD); }
	pkt[np++] = b;
}

static void send(uint32_t us)
{
	static uint8_t pay[16 * SCOPE_DL_MAX + 16];
	static size_t left, at;
	const uint16_t n = (uint16_t)dl.n, orbits = (uint16_t)scope_dl_orbits(&dl);
	uint8_t sum = 0;

	if (!left) {   /* else the last one is still on its way: this frame is left out */
		memcpy(pay, &us, 4);
		memcpy(pay + 4, &n, 2);
		memcpy(pay + 6, &orbits, 2);
		memcpy(pay + 8, dl.items, n * sizeof dl.items[0]);
		size_t len = 8 + n * sizeof dl.items[0];
		pay[len++] = 0x02;   /* VIEWER_SCREEN, a scope */
		np = 0;
		pkt[np++] = 0xFE; pkt[np++] = 'V'; pkt[np++] = 'F';
		esc((uint8_t)len); esc((uint8_t)(len >> 8));
		for (size_t i = 0; i < len; i++) { sum = (uint8_t)(sum + pay[i]); esc(pay[i]); }
		esc(sum);
		at = 0;
		left = np;
	}
	const ssize_t w = write(STDOUT_FILENO, pkt + at, left);
	if (w > 0) { at += (size_t)w; left -= (size_t)w; }
}

/* ---- The picture */

/* clock: also to the clock, at that time; its tube's picture is then the page's, too (each picture counts as a frame) */
static void strokes(bool clock, uint32_t ms)
{
	static struct smw_shape s[SMW_SHAPES];
	static unsigned frame;
	const bool wide = !clock || clock_wide();
	const int n = smw_picture(&(struct smw_src){rom, snes->ram, snes->ppu->vram, snes->ppu->cgram}, frame, wide, s, SMW_SHAPES);
	frame++;
	if (clock) (wide ? clock_shapes_wide : clock_shapes)(ms, (const doomlines_shape_t *)s, n);
	scope_dl_begin(&dl, 0.0f, 0.0f);
	scope_dl_round(&dl, wide ? 0.0f : SCOPE_TUBE_R);
	scope_dl_gain(&dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	for (int i = 0; i < n; i++) {
		dl.bright = s[i].part != SMW_BACK ? 3.0f : s[i].kind == SMW_LINE ? 1.0f : 2.0f;   /* as the clock's VIDEO scene */
		const int k = dl.n;
		if (s[i].kind == SMW_LINE) scope_line(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3]);
		else scope_ellipse(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3], s[i].mask);
		if (s[i].part == SMW_BACK) scope_dl_window_short(&dl, k);
	}
}

/* ---- The keys */
static const struct { SDL_Keycode key; int button; } keys[] = {   /* B Y Select Start up down left right A X L R */
	{SDLK_x, 0}, {SDLK_SPACE, 0}, {SDLK_y, 1}, {SDLK_z, 1}, {SDLK_BACKSPACE, 2}, {SDLK_RETURN, 3}, {SDLK_UP, 4}, {SDLK_DOWN, 5},
	{SDLK_LEFT, 6}, {SDLK_RIGHT, 7}, {SDLK_c, 8}, {SDLK_a, 10}, {SDLK_d, 11},
};

static void to_frame(int frame, char **way, int n)
{
	for (int f = 1; f <= frame; f++) {
		for (int i = 0; i < n; i++) way_word(snes, way[i], f);
		snes_runFrame(snes);
	}
	for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, false);
}

int main(int argc, char **argv)
{
	FILE *f = argc >= 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) { fprintf(stderr, "smw_play ROM SRAM [--to=FRAME KEYS ...]\n"); return 1; }
	const int len = (int)fread(rom, 1, sizeof rom, f);
	fclose(f);
	/* LakeSnes talks on stdout: that goes to stderr, the packets have the real one */
	const int packets = dup(STDOUT_FILENO);
	dup2(STDERR_FILENO, STDOUT_FILENO);
	snes = snes_init();
	if (!snes_loadRom(snes, rom, len)) return 1;
	if ((f = fopen(argv[2], "rb"))) {
		const int n = (int)fread(sram, 1, sizeof sram, f);
		fclose(f);
		if (!snes_loadBattery(snes, sram, n)) fprintf(stderr, "%s doesn't fit: not used\n", argv[2]);
	}
	fflush(stdout);
	dup2(packets, STDOUT_FILENO);
	signal(SIGPIPE, SIG_IGN);
	fcntl(STDOUT_FILENO, F_SETFL, fcntl(STDOUT_FILENO, F_GETFL) | O_NONBLOCK);

	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   /* one looks at the simulator, not at the window */
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
	SDL_Window *win = SDL_CreateWindow("Super Mario World", 40, 80, 768, 672, SDL_WINDOW_RESIZABLE);
	SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0);
	SDL_RenderSetLogicalSize(ren, 512, 448);
	SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, 512, 480);
	const SDL_AudioSpec want = {.freq = RATE, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024};
	const SDL_AudioDeviceID snd = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
	if (snd) SDL_PauseAudioDevice(snd, 0);

	if (argc > 3 && !strncmp(argv[3], "--to=", 5)) to_frame(atoi(argv[3] + 5), argv + 4, argc - 4);
	const char *secs = getenv("SMW_SECONDS"), *where = getenv("SMW_CLOCK");
	const bool wifi = where && *where && !clock_start(strcmp(where, "1") ? where : NULL);
	const uint32_t end = secs ? SDL_GetTicks() + 1000u * (uint32_t)atoi(secs) : 0;
	const double tick = (double)SDL_GetPerformanceFrequency() / FPS;
	double next = (double)SDL_GetPerformanceCounter(), work = 0.0, most = 0.0;
	unsigned held = 0, frames = 0;
	for (bool run = true; run;) {
		const bool behind = (double)SDL_GetPerformanceCounter() - next > 0.25 * tick;
		SDL_Event e;
		while (SDL_PollEvent(&e)) {
			pad_event(&e);
			if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) run = false;
			else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
				for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
					if (keys[i].key == e.key.keysym.sym) held = e.type == SDL_KEYDOWN ? held | 1u << keys[i].button : held & ~(1u << keys[i].button);
			}
		}
		if (end && SDL_GetTicks() > end) run = false;
		unsigned b = pad_buttons(false, false);
		if (!SDL_IsGameController(0)) {   /* the clock's: A jumps, B runs; the menus' X is the same as Y here. MENU spins, VOLUME the reserve */
			for (int i = 0; i < SDL_NumJoysticks() && i < 1; i++) {
				SDL_Joystick *j = SDL_JoystickFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
				if (j) b |= (SDL_JoystickGetButton(j, 4) ? 1u << 8 : 0) | (SDL_JoystickGetButton(j, 5) ? 1u << 2 : 0);
			}
		}
		b |= held;
		for (int i = 0; i < 12; i++) snes_setButtonState(snes, 1, i, b >> i & 1);
		snes_runFrame(snes);
		static int16_t pcm[2 * (RATE / 60 + 1)];
		const int ns = (int)(RATE / FPS + 0.5);
		snes_setSamples(snes, pcm, ns);
		if (snd && SDL_GetQueuedAudioSize(snd) < 4u * RATE / 8) SDL_QueueAudio(snd, pcm, (Uint32)ns * 4);

		snes_setPixels(snes, pix);
		const double t0 = (double)SDL_GetPerformanceCounter();
		const uint32_t ms = (uint32_t)(next * 1000.0 / (double)SDL_GetPerformanceFrequency());   /* even, not when it was ready */
		strokes(wifi && clock_poll(ms), ms);
		const double t1 = ((double)SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
		work += t1;
		most = fmax(most, t1);
		frames++;
		send((uint32_t)(SDL_GetPerformanceCounter() * 1000000 / SDL_GetPerformanceFrequency()));

		SDL_UpdateTexture(tex, NULL, pix, 512 * 4);
		if (!behind) {   /* as in smk_play.c: the window waits for the display, a little slower than the game */
			SDL_RenderClear(ren);
			SDL_RenderCopy(ren, tex, &(SDL_Rect){0, 16, 512, 448}, NULL);
			SDL_RenderPresent(ren);
		}
		next += tick;
		const double now = (double)SDL_GetPerformanceCounter();
		if (now - next > 10 * tick) next = now;   /* the Mac was busy or asleep */
		else if (next > now) SDL_Delay((Uint32)((next - now) * 1000.0 / (double)SDL_GetPerformanceFrequency()));
	}
	if (wifi) clock_stop();
	if (secs) fprintf(stderr, "%u frames, the strokes %.2f ms each, at most %.1f\n", frames, work / frames, most);
	const int n = snes_saveBattery(snes, sram);
	if (n > 0 && n <= (int)sizeof sram && (f = fopen(argv[2], "wb"))) { fwrite(sram, 1, (size_t)n, f); fclose(f); }
	SDL_Quit();
	return 0;
}
