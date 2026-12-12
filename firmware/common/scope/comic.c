/*
 * COMICS: xkcd comics converted on the Mac (simulator/tools/comic.js, packed
 * by the controller's make comics) and played from a pack in memory: a title
 * page with the credit the licence asks for, then the comic's pages, each the
 * whole picture with the next speeches, the text in the clock's font.
 *
 * The pack, all numbers little endian, read byte by byte (it may sit
 * unaligned in flash):
 *   "CMX1", u16 count, u16 0, u32 offset[count] (from the pack's start)
 *   a comic: u16 number, u8 n + n bytes title (UTF-8, characters of the
 *     font), u8 pages, a list (the picture), then a list for each page
 *   a list: u16 n, then n shapes, each a u8 kind and
 *     0 line:    i16 x1, y1, x2, y2
 *     1 ellipse: i16 cx, cy, rx, ry
 *     2 text:    i16 x, y, h (centre, cap height), u8 n + n bytes
 *   coordinates in picture units * 16384
 */
#include <string.h>

#include "game.h"
#include "scope.h"

#define TITLE_S 4.0f          /* the title page */
#define PAGE_S 4.0f           /* a page, and for each character of text on it */
#define CHAR_S 0.06f
#define PAGE_MAX_S 15.0f

static const uint8_t *pack;
static uint32_t pack_size;
static int count;

static int idx, page;         /* page -1: the title */
static float t, page_s;
static struct scope_input last;

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static float co(const uint8_t *p) { return (float)(int16_t)u16(p) * (1.0f / 16384.0f); }

/* The size of one shape, 0 if it runs past the end */
static uint32_t shape_size(uint32_t at)
{
	if (at >= pack_size) return 0;
	const uint8_t k = pack[at];
	uint32_t n = k == 2 ? (at + 7 < pack_size ? 8u + pack[at + 7] : 0) : k < 2 ? 9 : 0;
	return n && at + n <= pack_size ? n : 0;
}

/* Past a list: its end, 0 if it is broken. With dl and text: also draws it,
 * and text counts its characters */
static uint32_t list(uint32_t at, struct scope_dl *dl, int *text)
{
	if (at + 2 > pack_size) return 0;
	const int n = u16(pack + at);
	at += 2;
	for (int i = 0; i < n; i++) {
		const uint32_t sz = shape_size(at);
		if (!sz) return 0;
		const uint8_t *p = pack + at;
		if (p[0] == 2) {
			if (text) *text += p[7];
			if (dl) {
				char s[256];
				memcpy(s, p + 8, p[7]);
				s[p[7]] = 0;
				scope_text(dl, s, co(p + 1), co(p + 3), co(p + 5));
			}
		} else if (dl) {
			if (p[0] == 0) scope_line(dl, co(p + 1), co(p + 3), co(p + 5), co(p + 7));
			else scope_ellipse(dl, co(p + 1), co(p + 3), co(p + 5), co(p + 7), 0xFF);
		}
		at += sz;
	}
	return at;
}

/* Where comic i starts, 0 if it doesn't check out */
static uint32_t comic_at(int i)
{
	if (i < 0 || i >= count) return 0;
	const uint32_t at = u32(pack + 8 + 4 * (uint32_t)i);
	if (at + 4 > pack_size || at + 4 + pack[at + 2] > pack_size) return 0;
	return at;
}

/* The pages of comic i, and where its picture's list starts */
static int pages_of(int i, uint32_t *pic)
{
	const uint32_t at = comic_at(i);
	if (!at) return 0;
	const uint32_t p = at + 3 + pack[at + 2];
	*pic = p + 1;
	return pack[p];
}

/* Draw page pg of comic i (also: count its characters); false if it is broken */
static bool draw_page(int i, int pg, struct scope_dl *dl, int *text)
{
	uint32_t at;
	const int n = pages_of(i, &at);
	if (pg >= n) return false;
	at = list(at, dl, NULL);   /* the picture */
	for (int q = 0; at && q < pg; q++) at = list(at, NULL, NULL);
	return at && list(at, dl, text);
}

static float page_time(void)
{
	if (page < 0) return TITLE_S;
	int chars = 0;
	draw_page(idx, page, NULL, &chars);
	const float s = PAGE_S + CHAR_S * (float)chars;
	return s < PAGE_MAX_S ? s : PAGE_MAX_S;
}

static void go(int i, int pg)
{
	idx = count ? (i % count + count) % count : 0;
	page = pg;
	t = 0;
	page_s = page_time();
}

void comic_pack(const uint8_t *data, uint32_t size)
{
	pack = NULL;
	pack_size = 0;
	count = 0;
	if (!data || size < 8 || memcmp(data, "CMX1", 4)) return;
	const int n = u16(data + 4);
	if (8u + 4u * (uint32_t)n > size) return;
	pack = data;
	pack_size = size;
	count = n;
	if (idx >= count) idx = 0;
}

int comic_count(void) { return count; }

void comic_reset(void)
{
	last = (struct scope_input){0};
	go(idx, -1);
}

void comic_update(float dt, struct scope_input in)
{
	if (!count) return;
	if (in.right && !last.right) go(idx + 1, -1);
	else if (in.left && !last.left) go(idx - 1, -1);
	else if (in.fire && !last.fire) t = page_s;
	last = in;
	t += dt;
	if (t < page_s) return;
	uint32_t pic;
	if (page + 1 < pages_of(idx, &pic)) go(idx, page + 1);
	else go(idx + 1, -1);
}

/* A line of text centred on y, as large as h, smaller if it would be wider than w */
static void fit_text(struct scope_dl *dl, const char *s, float y, float h, float w)
{
	const float tw = scope_text_width(s, h);
	scope_text(dl, s, 0.0f, y, tw > w ? h * w / tw : h);
}

void comic_draw(struct scope_dl *dl)
{
	if (!count) {
		scope_text(dl, "NO COMICS", 0.0f, 0.12f, 0.12f);
		scope_text(dl, "MAKE COMICS", 0.0f, -0.12f, 0.09f);
		return;
	}
	const uint32_t at = comic_at(idx);
	if (page >= 0 && at && draw_page(idx, page, dl, NULL)) return;
	char title[260];
	if (at) {
		const int n = pack[at + 2];
		memcpy(title, pack + at + 3, (size_t)n);
		title[n] = 0;
	} else strcpy(title, "?");
	char num[16];
	int v = at ? u16(pack + at) : 0, k = 0;
	char rev[8];
	do { rev[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 7);
	strcpy(num, "xkcd ");
	for (int q = 0; q < k; q++) num[5 + q] = rev[k - 1 - q];
	num[5 + k] = 0;
	fit_text(dl, num, 0.42f, 0.14f, 1.6f);
	fit_text(dl, title, 0.12f, 0.14f, 1.9f);
	fit_text(dl, "by Randall Munroe", -0.22f, 0.08f, 1.6f);
	fit_text(dl, "xkcd.com  CC BY-NC 2.5", -0.42f, 0.07f, 1.6f);
}
