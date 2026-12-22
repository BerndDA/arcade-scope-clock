/* GAME BOY, see gameboy_scene.h */
#include "gameboy_scene.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "c64.h"   /* C64_OUT_CLOCK_HZ */
#include "gameboy.h"
#include "marioland.h"
#include "mode.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "store.h"
#include "viewer.h"
#include "vfill.h"

_Static_assert(GBR_STEPS == VF_STEPS && GAMEBOY_H <= VF_ORBIT_MAX, "the picture as a video frame");

#define FRAMES 3                     /* one on the screen, one waiting, one being drawn */
#define PHASE (-1.2f)                /* play.js's default: set on the HM 412 */
#define KEY_HOLD_MS 150              /* a terminal sends no key-up (main.c) */

#define LEAD_US 30000                /* the SID writes so far behind the emulator: a frame may take 13 ms and start late */
#define LEAD_MIN 15000

static int chosen;
static bool loaded, on;              /* a cartridge runs; its picture is on */
static bool sounds;                  /* it has the SID, the clock's own sounds are off */
static bool strokes = true;          /* the games that can: drawn as strokes, in ordinary lists */
static bool can, listed;             /* this one can; it is drawn so now */
static uint8_t mem[0x10000] MODE_VAR(gameboy);   /* the machine, with the cartridge's RAM */
static uint8_t *spare;               /* what the shared RAM has left */
static size_t spare_size;
static const char *why;              /* it doesn't */
static const uint8_t *rom;
static uint32_t rom_size;

static struct vframe frames[FRAMES];
static struct vframe *last, *drawing;
static uint32_t got[(GAMEBOY_H + 31) / 32];   /* the lines drawn in this frame */
static int nlines;
static unsigned frame_no;
static struct gbr_tables *tables;
static float phase = PHASE;
static uint64_t due;                 /* the next frame's time */
static int skipped;                  /* pictures left out in a row */
static uint32_t held[8];             /* the console's keys: until when, by the button's bit */
static struct { uint32_t n, sum, max, drawn, slips, list_sum, list_max; } took;

int gameboy_cart_count(void) { return store_count("gameboy/"); }

const char *gameboy_cart_name_at(int i)
{
	const struct store_file *f = store_nth("gameboy/", i);
	return f ? store_label(f) : "";
}

const char *gameboy_cart_name(void)
{
	const int n = gameboy_cart_count();
	return n ? gameboy_cart_name_at(chosen % n) : "NO ROMS";
}

void gameboy_cart_set(int i)
{
	if (i >= 0 && i < gameboy_cart_count()) chosen = i;
}

void gameboy_cart_step(int dir)
{
	const int n = gameboy_cart_count();
	if (n) chosen = ((chosen + dir) % n + n) % n;
}

/* ---- the sound: the Game Boy's registers as SID writes (gb2sid.h), each at its cycle's time, LEAD_US behind */

static uint64_t start_us;            /* when this frame's writes begin */
static uint32_t frame_c0;            /* its first cycle */
static uint32_t last_to;             /* the last write's time */

static void sid_emit(void *ctx, uint32_t at, uint8_t reg, uint8_t val)
{
	(void)ctx;
	uint32_t to = (uint32_t)start_us + (uint32_t)(int32_t)((float)(int32_t)(at - frame_c0) * (1e6f / (float)GB2SID_HZ));
	if ((int32_t)(to - last_to) < 0) to = last_to;   /* never backwards: the queue wants them in order */
	last_to = to;
	sid_bus_queue(to, reg, val);
	viewer_sid(to, reg, val, C64_OUT_CLOCK_HZ);
}

static void sid_hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

/* On, or on again: as it was */
static void sid_on(void)
{
	sid_bus_model(settings.sid_auto ? false : settings.sid8580);   /* (the menu may have changed it) */
	start_us = time_us_64() + LEAD_US;
	last_to = (uint32_t)start_us;
	frame_c0 = gameboy_cycle();
	gameboy_sound_again();
}

/* The next frame's writes: a frame after the last's, unless it fell behind */
static void sid_frame(uint64_t t0)
{
	start_us += GAMEBOY_FRAME_US;
	if (start_us < t0 + LEAD_MIN || start_us > t0 + 2 * LEAD_US) start_us = t0 + LEAD_US;
	frame_c0 = gameboy_frame_start();
}

/* The emulator's: a line of the frame that is being drawn */
static void line(const uint8_t *shades, int y)
{
	if (!drawing || y < 0 || y >= GAMEBOY_H) return;
	gbr_line(tables, shades, y, frame_no, (uint32_t *)(uintptr_t)(drawing->bits + y * GBR_ROW));
	got[y / 32] |= 1u << (y % 32);
	nlines++;
}

/* The lists' memory (96 KB) is ours: the frames, the tables, and in the rest the start of the ROM, which is
 * faster there than in the flash */
static void picture_on(void)
{
	size_t size;

	last = drawing = NULL;
	skipped = 0;
	due = time_us_64();
	on = true;
	listed = can && strokes;
	sid_on();
	if (listed) {                        /* the lists stay; the ROM's start in what the shared RAM has left */
		const uint32_t n = spare_size < rom_size ? (uint32_t)spare_size : rom_size;
		memcpy(spare, rom, n);
		gameboy_rom_copy(spare, n);
		return;
	}
	uint8_t *at = beam_video_start(&size);

	memset(at, 0, FRAMES * GBR_BYTES);
	for (int i = 0; i < FRAMES; i++) {
		frames[i] = (struct vframe){.n = GAMEBOY_H, .steps = VF_STEPS, .lines = true, .bits = at};
		at += GBR_BYTES;
	}
	tables = (struct gbr_tables *)at;
	at += sizeof *tables;
	size -= FRAMES * GBR_BYTES + sizeof *tables;
	gbr_init(tables, phase);
	const uint32_t n = size < rom_size ? (uint32_t)size : rom_size;
	memcpy(at, rom, n);
	gameboy_rom_copy(at, n);
	due = time_us_64();
}

static void picture_off(void)
{
	if (!on) return;
	on = false;
	sid_hush();
	gameboy_rom_copy(NULL, 0);
	if (!listed) beam_video_stop();
}

static void enter(bool attract)
{
	(void)attract;                       /* (only from the menu) */
	loaded = false;
	memset(&took, 0, sizeof took);
	memset(held, 0, sizeof held);
	const int n = gameboy_cart_count();
	if (!n) {
		why = "MAKE GAMEBOY";
		printf("gameboy: no ROMs in the flash (make gameboy)\n");
		return;
	}
	const struct store_file *f = store_nth("gameboy/", chosen % n);
	rom = store_data(f);
	rom_size = f->size;
	why = gameboy_init(mem, sizeof mem, rom, rom_size, line);
	loaded = !why;
	can = false;
	if (loaded) {
		sounds = true;
		sound_pause();
		sid_hush();
		frame_c0 = gameboy_cycle();
		start_us = time_us_64() + LEAD_US;
		last_to = (uint32_t)start_us;
		gameboy_sound(C64_OUT_CLOCK_HZ, sid_emit);
	}
	if (loaded && marioland_is(rom, rom_size)) {
		const size_t at = (gameboy_used() + 7) & ~(size_t)7, need = (marioland_size() + 7) & ~(size_t)7;
		if (at + need <= sizeof mem) {
			can = true;
			marioland_start(mem + at);
			spare = mode_ram_rest(MODE_GAMEBOY | MODE_SPRITES, &spare_size);
			if (spare_size < sizeof mem - at - need) {
				spare = mem + at + need;
				spare_size = sizeof mem - at - need;
			}
		}
	}
	printf("gameboy: %s (%lu bytes)%s%s\n", store_label(f), (unsigned long)rom_size, why ? ": " : "", why ? why : "");
}

static void leave(void)
{
	picture_off();
	loaded = false;
	if (sounds) {
		sid_hush();
		sound_resume();
		sounds = false;
	}
}

bool gameboy_playing(void) { return on; }

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	(void)in;                            /* (the console's keys: gameboy_key) */
	if (!loaded) return;
	if (paused) {
		picture_off();
		return;
	}
	if (!on) picture_on();

	uint8_t b = 0;
	if (pad.buttons & PAD_A) b |= GAMEBOY_A;
	if (pad.buttons & PAD_B) b |= GAMEBOY_B;
	if (pad.buttons & PAD_SELECT) b |= GAMEBOY_SELECT;
	if (pad.buttons & PAD_START) b |= GAMEBOY_START;
	if (pad.right) b |= GAMEBOY_RIGHT;
	if (pad.left) b |= GAMEBOY_LEFT;
	if (pad.up) b |= GAMEBOY_UP;
	if (pad.down) b |= GAMEBOY_DOWN;
	const uint32_t now = to_ms_since_boot(get_absolute_time());
	for (int i = 0; i < 8; i++)
		if (held[i]) {
			if ((int32_t)(held[i] - now) > 0) b |= (uint8_t)(1u << i);
			else held[i] = 0;
		}
	/* A d-pad can't be pressed both ways, and some games go wrong if it is */
	if ((b & (GAMEBOY_LEFT | GAMEBOY_RIGHT)) == (GAMEBOY_LEFT | GAMEBOY_RIGHT)) b &= (uint8_t)~(GAMEBOY_LEFT | GAMEBOY_RIGHT);
	if ((b & (GAMEBOY_UP | GAMEBOY_DOWN)) == (GAMEBOY_UP | GAMEBOY_DOWN)) b &= (uint8_t)~(GAMEBOY_UP | GAMEBOY_DOWN);
	gameboy_buttons(b);
}

/* Where the picture goes: on the tube its corners on the round edge (less the drift), on a scope about its
 * height. The burn-in drift as every other scene's (main.c drift) */
static void place(struct vframe *f)
{
	const bool tube = settings.round;
	const float r = tube ? SCOPE_TUBE_R - 0.04f : 1.27f;
	const float gx = tube ? SCOPE_TUBE_GAIN_X : 1.0f, gy = tube ? SCOPE_TUBE_GAIN_Y : 1.0f;
	const float hw = r * (160.0f / 215.26f), hh = r * (144.0f / 215.26f);   /* (160, 144: the diagonal 215.26) */
	const uint64_t ms = time_us_64() / 1000;

	f->a = hw * gx;
	f->b = hh * gy;
	f->c = 2.0f * GBR_LINE_E / (float)GAMEBOY_H * f->b;
	f->ox = settings.drift ? 0.03f * gx * sinf((float)(ms % 609469u) * (6.2831853f / 609469.0f)) : 0.0f;
	f->oy = settings.drift ? 0.03f * gy * sinf((float)(ms % 823097u) * (6.2831853f / 823097.0f) + 1.0f) : 0.0f;
}

bool gameboy_poll(void)
{
	if (!on) return false;
	const uint64_t t0 = time_us_64();
	if (t0 < due) return false;
	if (t0 - due > 4 * GAMEBOY_FRAME_US) {   /* far behind (a flash write, a heavy stretch): from here on */
		due = t0;
		took.slips++;
	}
	/* Late: the game keeps its speed and a picture is left out, two in a row at most */
	const bool draw = t0 - due < GAMEBOY_FRAME_US || skipped >= 2;
	due += GAMEBOY_FRAME_US;

	drawing = NULL;
	if (draw && !listed)
		for (int i = 0; i < FRAMES && !drawing; i++)
			if (&frames[i] != last && !beam_video_busy(&frames[i])) drawing = &frames[i];
	skipped = drawing || (listed && draw) ? 0 : skipped + 1;
	memset(got, 0, sizeof got);
	nlines = 0;
	frame_no++;
	if (can) marioland_before();
	sid_frame(t0);
	if (!gameboy_frame(drawing != NULL)) {
		picture_off();
		loaded = false;
		why = "THE GAME CRASHED";
		printf("gameboy: the game crashed\n");
		return false;
	}
	if (drawing && nlines) {             /* (none: its screen is off, the last picture stays) */
		if (last)
			for (int y = 0; y < GAMEBOY_H; y++)
				if (!(got[y / 32] >> (y % 32) & 1))
					memcpy((uint8_t *)(uintptr_t)drawing->bits + y * GBR_ROW, last->bits + y * GBR_ROW, GBR_ROW);
		place(drawing);
		last = drawing;                  /* before the output gets it */
		beam_video_show(drawing);
		took.drawn++;
	}
	drawing = NULL;
	const uint32_t us = (uint32_t)(time_us_64() - t0);
	took.n++;
	took.sum += us;
	if (us > took.max) took.max = us;
	return listed && draw;
}

void gameboy_strokes_draw(struct scope_dl *dl)
{
	const uint64_t t0 = time_us_64();
	marioland_draw(dl);
	const uint32_t us = (uint32_t)(time_us_64() - t0);
	took.drawn++;
	took.list_sum += us;
	if (us > took.list_max) took.list_max = us;
}

void gameboy_set_strokes(bool s)
{
	if (s == strokes) return;
	picture_off();                       /* the next update starts it the other way */
	strokes = s;
}

static void draw(struct scope_dl *dl)
{
	scope_text(dl, "GAME BOY", 0.0f, 0.12f, 0.12f);
	if (why) scope_text(dl, why, 0.0f, -0.12f, 0.07f);
}

bool gameboy_key(int c, bool arrow)
{
	int bit;

	if (!on) return false;
	if (arrow) bit = c == 'A' ? 6 : c == 'B' ? 7 : c == 'C' ? 4 : c == 'D' ? 5 : -1;
	else bit = c == ' ' || c == 'x' ? 0 : c == 'z' ? 1 : c == 8 || c == 127 ? 2 : c == '\r' || c == '\n' ? 3 : -1;
	if (bit < 0) return false;
	held[bit] = (to_ms_since_boot(get_absolute_time()) + KEY_HOLD_MS) | 1u;
	return true;
}

float gameboy_phase(void) { return phase; }

void gameboy_set_phase(float deg)
{
	phase = deg;
	if (on && !listed) gbr_init(tables, phase);
}

static const char *stats(void)
{
	static char s[320];

	if (!on) return "";
	int n = snprintf(s, sizeof s, "a frame takes %lu us, at most %lu, of 16743; %lu of %lu drawn, %lu times fell behind",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, (unsigned long)took.drawn,
	         (unsigned long)took.n, (unsigned long)took.slips);
	if (listed && took.drawn && n < (int)sizeof s)
		snprintf(s + n, sizeof s - (size_t)n, "; its strokes %lu us, at most %lu", (unsigned long)(took.list_sum / took.drawn), (unsigned long)took.list_max);
	const int m = (int)strlen(s);
	struct sid_bus_stats sb;
	sid_bus_get_stats(&sb, true);
	const struct gb2sid *g = gameboy_sound_state();
	snprintf(s + m, sizeof s - (size_t)m, "; SID: %lu writes, latest %lu us late, %lu dropped; %lu drums, %lu in a voice that sounded", (unsigned long)sb.writes,
	         (unsigned long)sb.late_max, (unsigned long)sb.dropped, (unsigned long)g->drums, (unsigned long)g->borrowed);
	memset(&took, 0, sizeof took);
	return s;
}

static bool there(void) { return gameboy_cart_count() > 0; }

const struct mode gameboy_mode = {
	.parts = MODE_GAMEBOY | MODE_SPRITES,
	.there = there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,   /* no picture: why not */
	.stats = stats,
};
