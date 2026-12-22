/*
 * The Game Boy on the host (make check, make still).
 *   gameboy_test check cpu_instrs instr_timing dmg-acid2.gb    the test ROMs, and the picture's lines
 *   gameboy_test still ROM OUT.pgm FRAMES [BUTTONS@FRAME ...]  what the beam draws after FRAMES frames: the light of
 *        the last 4, beside the Game Boy's own picture. BUTTONS: of A B s (Select) S (Start) R L U D, for 6 frames
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../gameboy.c"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t mem[0x10000 / 8];
static uint8_t screen[GAMEBOY_H][GAMEBOY_W];
static struct gbr_tables tab;
static uint32_t bits[GAMEBOY_H][GBR_STEPS / 32];
static unsigned frame_no;
static char text[2048];
static size_t ntext;

static void line(const uint8_t *shades, int y)
{
	memcpy(screen[y], shades, GAMEBOY_W);
	gbr_line(&tab, shades, y, frame_no, bits[y]);
}

static void serial(struct gb_s *g, const uint8_t c)
{
	(void)g;
	if (ntext + 1 < sizeof text) text[ntext++] = (char)c;
}

static uint8_t *load(const char *path, uint32_t *n)
{
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(1); }
	static uint8_t b[0x800000];
	*n = (uint32_t)fread(b, 1, sizeof b, f);
	fclose(f);
	return b;
}

static void start(const char *path)
{
	uint32_t n;
	const uint8_t *r = load(path, &n);
	const char *e = gameboy_init(mem, sizeof mem, r, n, line);
	if (e) { printf("%s: %s\n", path, e); exit(1); }
}

/* One of Blargg's: its result comes over the link cable */
static void blargg(const char *path)
{
	start(path);
	gb_init_serial(gb, serial, NULL);
	ntext = 0;
	memset(text, 0, sizeof text);
	int f = 0;
	while (f < 6000 && !strstr(text, "Passed") && !strstr(text, "Failed")) { gameboy_frame(false); f++; }
	CHECK(strstr(text, "Passed") && !strstr(text, "Failed"), "%s: %s", path, text);
	if (!fails) printf("%s: passed (%d frames)\n", path, f);
}

static void lines(void)
{
	/* Each grey as bright as it should be, anywhere on the line; each step over its own pixel */
	static const float want[4] = {1.0f, 0.5227f, 0.1724f, 0.0f};
	uint8_t s[GAMEBOY_W];
	uint32_t b[GBR_STEPS / 32];
	for (int g = 0; g < 4; g++) {
		float light[8] = {0}, full[8] = {0};
		memset(s, g, sizeof s);
		for (unsigned f = 0; f < 8; f++) {
			gbr_line(&tab, s, 5, f, b);
			for (int k = 0; k < GBR_STEPS; k++) {
				full[gbr_pixel(k, -1.2f) / 20] += fabsf(sinf(((float)k + 0.5f) * 6.2831853f / GBR_STEPS - 1.2f * 6.2831853f / 360.0f));
				light[gbr_pixel(k, -1.2f) / 20] += (float)(b[k / 32] >> (k % 32) & 1);
			}
		}
		for (int i = 0; i < 8; i++) CHECK(fabsf(light[i] / full[i] - want[g]) < 0.04f, "shade %d, eighth %d: %.3f of the light, not %.3f", g, i, (double)(light[i] / full[i]), (double)want[g]);
	}
	for (int x = 0; x < GAMEBOY_W; x++) {
		int n = 0;
		memset(s, 3, sizeof s);
		s[x] = 0;
		for (unsigned f = 0; f < 8; f++) {
			gbr_line(&tab, s, 0, f, b);
			for (int k = 0; k < GBR_STEPS; k++)
				if (b[k / 32] >> (k % 32) & 1) { n++; CHECK(gbr_pixel(k, -1.2f) == x, "pixel %d lights step %d", x, k); }
		}
		CHECK(n >= 8, "pixel %d: lit on %d steps in 8 frames", x, n);
	}
	/* The quick way step by step the same as the plain one, any picture, any phase */
	static struct gbr_tables t;
	static const float ph[] = {-1.2f, 0.0f, 3.4f, -20.0f, 20.0f};
	int bad = 0;
	srand(1);
	for (int i = 0; i < 5; i++) {
		gbr_init(&t, ph[i]);
		for (int n = 0; n < 40; n++) {
			for (int x = 0; x < GAMEBOY_W; x++) s[x] = (uint8_t)(x && rand() % (n + 1) ? s[x - 1] : rand() & 3);
			gbr_line(&t, s, n, 3, b);
			for (int k = 0; k < GBR_STEPS; k++)
				bad += (int)(b[k / 32] >> (k % 32) & 1) != (s[gbr_pixel(k, ph[i])] < gbr_shades_lit(k, ph[i], (n * 3 + 3) & 7));
		}
	}
	CHECK(!bad, "%d steps differ from the plain way", bad);
	printf("lines: 4 greys, 160 pixels, 5 phases\n");
}

static int check(char **a)
{
	blargg(a[0]);
	blargg(a[1]);
	start(a[2]);
	for (int i = 0; i < 60; i++) gameboy_frame(true);
	uint32_t h = 2166136261u;   /* Peanut-GB's own test's picture, checked there, without its layer bits */
	for (int i = 0; i < GAMEBOY_W * GAMEBOY_H; i++) h = (h ^ (&screen[0][0])[i]) * 16777619u;
	CHECK(h == 0xB312E6F6u, "%s: another picture (%08x)", a[2], h);
	if (h == 0xB312E6F6u) printf("%s: the right picture\n", a[2]);
	/* 40 sprites on one line, the leftmost last: the first ten count (and nothing is written past them) */
	for (int i = 0; i < 40; i++) {
		gb->oam[4 * i] = 80;
		gb->oam[4 * i + 1] = (uint8_t)(168 - 4 * i);
	}
	gb->hram_io[IO_LCDC] |= LCDC_OBJ_ENABLE;
	gb->hram_io[IO_LY] = 66;
	__gb_draw_line(gb);
	/* An opcode there is none for ends it, without a hang */
	static uint8_t bad[0x8000];
	uint32_t n;
	memcpy(bad, load(a[2], &n), sizeof bad);
	bad[0x100] = 0xD3;
	CHECK(!gameboy_init(mem, sizeof mem, bad, sizeof bad, line) && !gameboy_frame(true), "a bad opcode goes on");
	bad[0x14D] ^= 1;
	CHECK(gameboy_init(mem, sizeof mem, bad, sizeof bad, line), "a bad checksum runs");
	lines();
	printf(fails ? "%d failed\n" : "ok\n", fails);
	return fails != 0;
}

#define Z 5   /* a Game Boy pixel's side in the still */
static int still(int argc, char **a)
{
	const int w = GAMEBOY_W * Z, h = GAMEBOY_H * Z, frames = atoi(a[2]), last = 4;
	static float lum[GAMEBOY_W * Z * GAMEBOY_H * Z];
	start(a[0]);
	for (int f = 1; f <= frames; f++) {
		uint8_t b = 0;
		for (int i = 3; i < argc; i++) {
			const char *at = strchr(a[i], '@');
			if (!at || f < atoi(at + 1) || f >= atoi(at + 1) + 6) continue;
			for (const char *c = a[i]; c < at; c++) { const char *q = strchr("ABsSRLUD", *c); if (q) b |= (uint8_t)(1u << (q - "ABsSRLUD")); }
		}
		gameboy_buttons(b);
		frame_no++;
		if (!gameboy_frame(true)) { printf("the game crashed in frame %d\n", f); return 1; }
		if (f <= frames - last) continue;
		for (int y = 0; y < GAMEBOY_H; y++)   /* the beam's way with the phase it was made for: a spot for each lit step */
			for (int k = 0; k < GBR_STEPS; k++) {
				if (!(bits[y][k / 32] >> (k % 32) & 1)) continue;
				const float phi = ((float)k + 0.5f) * 6.2831853f / GBR_STEPS - 1.2f * 6.2831853f / 360.0f;
				const float px = (1.0f - cosf(phi)) * 0.5f * (float)w, py = ((float)y + 0.5f - GBR_LINE_E * sinf(phi)) * Z;
				for (int j = (int)py - 5; j <= (int)py + 5; j++)
					for (int i = (int)px - 5; i <= (int)px + 5; i++)
						if (i >= 0 && j >= 0 && i < w && j < h) {
							const float dx = (float)i + 0.5f - px, dy = (float)j + 0.5f - py;
							lum[j * w + i] += expf(-(dx * dx + dy * dy) / (2.0f * 2.0f * 2.0f));
						}
			}
	}
	FILE *f = fopen(a[1], "wb");
	if (!f) { perror(a[1]); return 1; }
	fprintf(f, "P5 %d %d 255\n", 2 * w + 20, h);
	const float top = 2.0f * (float)last * 25.1f / (Z * Z) * 0.92f * 1.02f;   /* two passes, a spot's volume over a pixel */
	for (int j = 0; j < h; j++) {
		for (int i = 0; i < w; i++) fputc(255 - 85 * screen[j / Z][i / Z], f);
		for (int i = 0; i < 20; i++) fputc(0, f);
		for (int i = 0; i < w; i++) fputc((int)(255.0f * powf(fminf(1.0f, lum[j * w + i] / top), 1.0f / 1.6f)), f);
	}
	fclose(f);
	return 0;
}

int main(int argc, char **argv)
{
	gbr_init(&tab, -1.2f);
	if (argc == 5 && !strcmp(argv[1], "check")) return check(argv + 2);
	if (argc >= 5 && !strcmp(argv[1], "still")) return still(argc - 2, argv + 2);
	printf("usage: see the top of test/gameboy_test.c\n");
	return 1;
}
