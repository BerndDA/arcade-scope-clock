/*
 * Super Mario Kart to play on the Mac: the game in a window, with its sound; its race as strokes to stdout, in the
 * packets the clock sends its viewer page (firmware/controller/src/system/viewer.h), for play.js.
 * SMK_CLOCK: also to the clock's VIDEO scene over Wi-Fi, by Doom's sender (../doom/clock.c): its address, or 1: found
 * by broadcast; its SID plays the sound then, if its firmware can; SMK_SOUND=pcm:
 * the SNES' own sound instead, as samples; SMK_DELAY: the delay in ms; SMK_STATS=1: the clock's statistics; SMK_SECONDS: ends after so many.
 * SMK_STATE: a file that keeps the scene of --to, for the next time.
 * smk_play ROM SRAM [--menus | --to=FRAME KEYS ...]: SRAM, the cartridge's battery memory, kept there; --menus: not
 * straight to a race; --to: at full speed to that frame, with these keys on the way (as smk_host's): a scene to look at.
 */
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL.h>

#include "clock.h"
#include "scope.h"
#include "smk.h"
#include "smkmenus.h"
#include "smkppu.h"
#include "smkpad.h"
#include "smksid.h"
#include "snes.h"

#define FPS 60.0988
#define RATE 48000

static uint8_t rom[1 << 20], pix[512 * 480 * 4], sram[0x2000];
static Snes *snes;
static struct smk_track track;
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
static bool racing(uint32_t cameras)
{
	return cameras && snes->ppu->mode == 7;
}

_Static_assert(sizeof(struct smk_shape) == sizeof(doomlines_shape_t) && (int)SMK_BACK == (int)DOOMLINES_DIM, "the shapes are laid out alike");

static void clock_text(const char *text) { fprintf(stderr, "clock: %s\n", text); }

/* The track, traced again when it changes: coins are taken, and the tiles' pixels and colours come with a new one */
static void trace(void)
{
	static uint8_t map[0x4000], surf[0x100], seen[0x4000], had[8][0x100];
	static bool have[8];
	static uint16_t color[0x100];
	const uint8_t *ram = snes->ram, *now = ram + 0xB00;
	const int kind = ram[0x126] >> 1 & 7;
	uint8_t guess[0x100];
	bool fresh = memcmp(color, snes->ppu->cgram, sizeof color) != 0;

	for (int i = 0; i < 0x4000; i++) {
		const uint8_t p = (uint8_t)(snes->ppu->vram[i] >> 8);
		fresh |= seen[i] != p;
		seen[i] = p;
	}
	if (smk_is_race(ram)) {
		memcpy(had[kind], now, sizeof had[kind]);
		have[kind] = true;
	} else {   /* the choice of a course: the surfaces as in the last race on such a track, or a guess */
		if (!have[kind]) smk_guess(guess, ram + 0x10000, snes->ppu->vram, snes->ppu->cgram);
		now = have[kind] ? had[kind] : guess;
	}
	if (!fresh && !memcmp(map, ram + 0x10000, sizeof map) && !memcmp(surf, now, sizeof surf)) return;
	memcpy(color, snes->ppu->cgram, sizeof color);
	memcpy(map, ram + 0x10000, sizeof map);
	memcpy(surf, now, sizeof surf);
	if (!smk_trace(&track, map, surf, snes->ppu->vram, color)) fprintf(stderr, "a track with more edges than there is room for\n");
	smk_map_by_hand(&track, ram[0x124]);
}

/* This frame, for the round tube or a scope; race: a camera to see it by */
static int picture(bool race, const struct smk_ppu *p, unsigned t, bool wide, struct smk_shape *s)
{
	const uint8_t *ram = snes->ram;
	if (!race) return smk_menu(ram, p, snes->ppu->vram, &track, t, wide, s, SMK_SHAPES);
	const struct smk_dsp *d = smk_dsp();
	const struct smk_camera *c = &d->camera[(d->cameras - 1) % SMK_CAMERAS];   /* the lower half's, player 1's in a one-player game */
	struct smk_view v;
	struct smk_kart k[SMK_KARTS];
	struct smk_status st;
	smk_look(&v, c->in);
	const int nk = smk_karts(k, ram, c->in);
	smk_status(&st, k, ram);
	smk_over(ram, p, snes->ppu->vram, t, wide);
	return smk_over_end(s, smk_draw(&track, &v, k, nk, &st, wide, s, SMK_SHAPES), SMK_SHAPES);
}

/* ms: this frame's time; clock: its scene wants frames; seen: the race's camera has moved in this frame */
static void strokes(bool seen, uint32_t ms, bool clock)
{
	static struct smk_shape s[SMK_SHAPES];
	static struct smk_ppu p;
	static uint8_t screen;
	static unsigned t;
	static bool camera;
	const uint8_t *ram = snes->ram;

	if (ram[0x36] != screen) { camera = !t && smk_dsp()->cameras; screen = ram[0x36]; t = 0; }   /* (at first: a scene jumped to, perhaps a race that waits) */
	t++;
	camera |= seen;
	smk_ppu(&p, snes->ppu);
	const bool mode7 = snes->ppu->mode == 7, race = smk_is_race(ram) && camera && mode7;   /* a game that waits has no new camera */
	if (mode7 && (race || screen == 0x16)) trace();
	if (clock && !clock_wide()) clock_shapes(ms, (const doomlines_shape_t *)s, picture(race, &p, t, false, s));   /* the round tube */
	const int n = picture(race, &p, t, true, s);
	if (clock && clock_wide()) clock_shapes_wide(ms, (const doomlines_shape_t *)s, n);
	scope_dl_begin(&dl, 0.0f, 0.0f);
	scope_dl_round(&dl, 0.0f);
	scope_dl_gain(&dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	for (int i = 0; i < n; i++) {
		dl.bright = s[i].part != SMK_BACK ? 3.0f : s[i].kind == SMK_LINE ? 1.0f : 2.0f;   /* as the clock's VIDEO scene */
		if (s[i].kind == SMK_LINE) scope_line(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3]);
		else scope_ellipse(&dl, s[i].v[0], s[i].v[1], s[i].v[2], s[i].v[3], s[i].mask);
	}
}

/* ---- The sound on the clock's SID: the frame's ticks, at their time in it */
static uint32_t frame_ms, tick_us;
static void to_clock(void *ctx, uint32_t us, uint8_t reg, uint8_t val)
{
	(void)ctx;
	clock_write(frame_ms, tick_us + us, reg, val);
}

/* Or the sound chip's own output: a frame's samples from number `from` on, with the frame's before again */
#define GAIN 2.0f
#define TRAIL 20          /* ms after the picture: not heard, and Wi-Fi's late packets are still in time */
#define RATE_SNES 32093   /* 534 a frame, as LakeSnes makes them */
static void samples(uint32_t ms, uint32_t from)
{
	static uint32_t last_ms, last_from;
	int16_t s[1400];
	uint8_t b[1400];
	const bool two = from - last_from < 700;
	uint32_t first = two ? last_from : from;
	const uint32_t at = two ? last_ms : ms;
	const int n = smk_samples(s, 1400, &first);

	for (int i = 0; i < n; i++) b[i] = (uint8_t)lrintf(fmaxf(0.0f, fminf(255.0f, 128.0f + (float)s[i] * (GAIN / 256.0f))));
	clock_samples(at + TRAIL, first, b, n, RATE_SNES);
	last_ms = ms;
	last_from = from;
}

/* true: the clock plays it */
static bool sound(uint32_t ms, bool clock)
{
	static bool on;
	static int pcm = -1;
	static uint32_t last;
	struct smk_sound t[16];
	uint32_t now;
	int n = smk_sound_take(t, 16, &now);

	if (n == 16) {   /* the menus went by at full speed: that is over */
		while (smk_sound_take(t, 16, &now)) {}
		n = 0;
	}
	if (pcm < 0) pcm = getenv("SMK_SOUND") && !strcmp(getenv("SMK_SOUND"), "pcm");
	clock = clock && (pcm ? clock_pcm() : clock_sid());
	if (clock && !on) {
		smk_sid_reset();
		fprintf(stderr, pcm ? "sound: on the clock, the SNES' own\n" : "sound: on the clock's SID\n");
	}
	on = clock;
	if (clock && pcm) {
		samples(ms, last);
	} else if (clock) {
		frame_ms = ms;
		for (int i = 0; i < n; i++) {
			tick_us = (uint32_t)((float)(t[i].at - last) / (float)(now - last) * (float)(1e6 / FPS));
			smk_sid_tick(&t[i], to_clock, NULL);
		}
		clock_sound(ms, 8580);
	}
	last = now;
	return clock;
}

/* ---- The keys */
static const struct { SDL_Keycode key; int button; } keys[] = {   /* B Y Select Start up down left right A X L R */
	{SDLK_x, 0}, {SDLK_y, 1}, {SDLK_z, 1}, {SDLK_BACKSPACE, 2}, {SDLK_RETURN, 3}, {SDLK_UP, 4}, {SDLK_DOWN, 5},
	{SDLK_LEFT, 6}, {SDLK_RIGHT, 7}, {SDLK_c, 8}, {SDLK_s, 9}, {SDLK_a, 10}, {SDLK_SPACE, 11},
};

static void letters(void)   /* the game's, from the title as it goes by */
{
	static struct smk_ppu p;
	if (snes->ram[0x36] != 4) return;
	smk_ppu(&p, snes->ppu);
	smk_learn(snes->ram, snes->ppu->vram, &p);
}

/* To a scene: FRAME:BUTTONS and FRAME=ADDRESS,BYTE in the order of smk_host.c */
static void to_scene(int frame, char **keys, int n)
{
	static const char KEYS[] = "BYsSudlrAXLR";
	for (int f = 1; f <= frame; f++) {
		for (int i = 0; i < n; i++) {
			const char *w = strpbrk(keys[i], ":=");
			unsigned to, val;
			if (!w || atoi(keys[i]) != f) continue;
			if (*w == '=') { if (sscanf(w + 1, "%x,%x", &to, &val) == 2 && to < sizeof snes->ram) snes->ram[to] = (uint8_t)val; }
			else for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, strchr(w + 1, KEYS[b]) != NULL);
		}
		snes_runFrame(snes);
		letters();
	}
	for (int b = 0; b < 12; b++) snes_setButtonState(snes, 1, b, false);
}

/* A far scene's state, kept for the next time: the letters, then LakeSnes' state. (The DSP-1's isn't in it: for menus) */
static bool state(const char *name, bool keep)
{
	static uint8_t data[1 << 20];
	const int size = snes_saveState(snes, NULL);
	bool ok = size > 0 && size <= (int)sizeof data - SMK_FONT * 2;
	FILE *f = ok ? fopen(name, keep ? "wb" : "rb") : NULL;
	if (!f) return false;
	const size_t all = (size_t)size + SMK_FONT * 2;
	if (keep) {
		smk_font((uint16_t *)(void *)data, false);
		snes_saveState(snes, data + SMK_FONT * 2);
		ok = fwrite(data, 1, all, f) == all;
	} else {
		ok = fread(data, 1, sizeof data, f) == all && snes_loadState(snes, data + SMK_FONT * 2, size);
		if (ok) smk_font((uint16_t *)(void *)data, true);
	}
	fclose(f);
	return ok;
}

/* Through the menus at full speed: one player, GP, 50cc, Mario, the Mushroom Cup */
static void to_race(void)
{
	for (int n = 1; n <= 1640; n++) {
		const bool b = n >= 420 && n < 1560 && (n - 420) % 90 < 8;
		snes_setButtonState(snes, 1, 0, b);
		snes_setButtonState(snes, 1, 4, n >= 485 && n < 490);
		snes_runFrame(snes);
		letters();
	}
}

int main(int argc, char **argv)
{
	FILE *f = argc >= 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) { fprintf(stderr, "smk_play ROM SRAM [--menus]\n"); return 1; }
	const int len = (int)fread(rom, 1, sizeof rom, f);
	fclose(f);
	/* LakeSnes talks on stdout: that goes to stderr, the packets have the real one */
	const int packets = dup(STDOUT_FILENO);
	dup2(STDERR_FILENO, STDOUT_FILENO);
	snes = snes_init();
	smk_dsp_reset();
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

	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   /* one looks at the clock, not at the window */
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
	SDL_Window *win = SDL_CreateWindow("Super Mario Kart", 40, 80, 768, 672, SDL_WINDOW_RESIZABLE);
	SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0);
	SDL_RenderSetLogicalSize(ren, 512, 448);
	SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, 512, 480);
	const SDL_AudioSpec want = {.freq = RATE, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024};
	const SDL_AudioDeviceID snd = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
	if (snd) SDL_PauseAudioDevice(snd, 0);

	const bool scene = argc > 3 && !strncmp(argv[3], "--to=", 5);   /* laps are given away on the way: nothing of it is kept */
	const char *const kept = getenv("SMK_STATE");
	if (scene && kept && state(kept, false)) {}
	else if (scene) {
		to_scene(atoi(argv[3] + 5), argv + 4, argc - 4);
		if (kept) state(kept, true);
	}
	else if (!(argc > 3 && !strcmp(argv[3], "--menus"))) to_race();
	const char *where = getenv("SMK_CLOCK"), *late = getenv("SMK_DELAY"), *secs = getenv("SMK_SECONDS");
	if (late) clock_delay = atoi(late);
	if (getenv("SMK_STATS")) clock_says = clock_text;
	const bool wifi = where && *where && !clock_start(strcmp(where, "1") ? where : NULL);
	if (where && *where && !wifi) fprintf(stderr, "clock: no network, or a bad address\n");
	const uint32_t end = secs ? SDL_GetTicks() + 1000u * (uint32_t)atoi(secs) : 0;
	const double tick = (double)SDL_GetPerformanceFrequency() / FPS;
	double next = (double)SDL_GetPerformanceCounter();
	unsigned held = 0;    /* on the keyboard */
	bool race = false, quiet = false;   /* the clock has the sound */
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
		const unsigned b = held | pad_buttons(race, snes->ram[0xD71] >> 7);
		for (int i = 0; i < 12; i++) snes_setButtonState(snes, 1, i, b >> i & 1);
		const uint32_t cameras = smk_dsp()->cameras;
		snes_runFrame(snes);
		static int16_t pcm[2 * (RATE / 60 + 1)];
		const int ns = (int)(RATE / FPS + 0.5);
		snes_setSamples(snes, pcm, ns);
		if (snd && !quiet && SDL_GetQueuedAudioSize(snd) < 4u * RATE / 8) SDL_QueueAudio(snd, pcm, (Uint32)ns * 4);

		snes_setPixels(snes, pix);
		letters();
		const uint32_t ms = (uint32_t)(next * 1000.0 / (double)SDL_GetPerformanceFrequency());   /* even, not when it was ready */
		race = racing(smk_dsp()->cameras - cameras);
		const bool open = wifi && clock_poll(ms);
		quiet = sound(ms, open);
		strokes(race, ms, open);
		send((uint32_t)(SDL_GetPerformanceCounter() * 1000000 / SDL_GetPerformanceFrequency()));

		SDL_UpdateTexture(tex, NULL, pix, 512 * 4);
		/* The window waits for the Mac's display, 60.0 a second, a little slower than the game: left out when that has
		   made this frame start late, or everything would reach the clock later and later. (Not by the time now: the
		   frame's own work takes up to 7 ms, when macOS runs us slowly) */
		if (!behind) {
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
	const int n = scene ? 0 : snes_saveBattery(snes, sram);
	if (n > 0 && (f = fopen(argv[2], "wb"))) { fwrite(sram, 1, (size_t)n, f); fclose(f); }
	SDL_Quit();
	return 0;
}
