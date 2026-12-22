/* The Game Boy, see gameboy.h */
#include "gameboy.h"

#include <string.h>

#define ENABLE_SOUND 0
#define ENABLE_LCD 1
#define PEANUT_GB_12_COLOUR 0        /* only the four shades */
#include "peanut_gb/peanut_gb.h"

static struct gb_s *gb;
static const uint8_t *rom, *copy;
static uint32_t copied, cram_size;
static uint8_t *cram;
static gameboy_line_fn line_out;
static bool crashed;

static uint8_t rom_read(struct gb_s *g, const uint_fast32_t a)
{
	(void)g;
	return a < copied ? copy[a] : rom[a];
}

static uint8_t cram_read(struct gb_s *g, const uint_fast32_t a)
{
	(void)g;
	return a < cram_size ? cram[a] : 0xFF;
}

static void cram_write(struct gb_s *g, const uint_fast32_t a, const uint8_t v)
{
	(void)g;
	if (a < cram_size) cram[a] = v;
}

/* (returns: peanut_gb/README.md) */
static void on_error(struct gb_s *g, const enum gb_error_e e, const uint16_t a)
{
	(void)g;
	(void)a;
	if (e == GB_INVALID_OPCODE) crashed = true;
}

static void on_line(struct gb_s *g, const uint8_t *pixels, const uint_fast8_t line)
{
	(void)g;
	line_out(pixels, (int)line);
}

const char *gameboy_init(void *mem, size_t size, const uint8_t *r, uint32_t rom_size, gameboy_line_fn line)
{
	/* The header's codes before Peanut-GB looks them up in its tables */
	static const uint8_t ram_kb[] = {0, 8, 8, 32, 128, 64};
	if (rom_size < 0x8000 || r[0x148] > 8 || r[0x149] >= sizeof ram_kb) return "NOT A GAME BOY ROM";
	if (rom_size < 0x8000u << r[0x148]) return "THE ROM IS CUT SHORT";
	const uint32_t need = r[0x147] == 5 || r[0x147] == 6 ? 512 : ram_kb[r[0x149]] * 1024u;   /* 5, 6: MBC2, its own RAM */
	if (size < sizeof(struct gb_s) + need) return "TOO MUCH CARTRIDGE RAM";

	memset(mem, 0, size);
	gb = mem;
	cram = (uint8_t *)mem + sizeof(struct gb_s);
	cram_size = need;
	rom = r;
	copy = NULL;
	copied = 0;
	line_out = line;
	crashed = false;
	switch (gb_init(gb, rom_read, cram_read, cram_write, on_error, NULL)) {
	case GB_INIT_NO_ERROR: break;
	case GB_INIT_CARTRIDGE_UNSUPPORTED: return "CARTRIDGE NOT SUPPORTED";
	default: return "NOT A GAME BOY ROM";
	}
	gb_init_lcd(gb, on_line);
	return NULL;
}

void gameboy_rom_copy(const uint8_t *c, uint32_t n)
{
	copied = 0;
	copy = c;
	copied = c ? n : 0;
}

struct gameboy_view gameboy_look(void) { return (struct gameboy_view){gb->vram, gb->oam, gb->wram, gb->hram_io}; }
size_t gameboy_used(void) { return (sizeof *gb + cram_size + 7) & ~(size_t)7; }

void gameboy_buttons(uint8_t pressed) { gb->direct.joypad = (uint8_t)~pressed; }

bool gameboy_frame(bool draw)
{
	gb->display.lcd_draw_line = draw ? on_line : NULL;
	gb_run_frame(gb);
	return !crashed;
}
