/* smwmenus.h. The words are the third layer's characters, read back as text and written in the clock's own font */
#include "smwmenus.h"

#include <stdio.h>
#include <string.h>

#include "smwdraw.h"

static const struct smw_src *S;
static unsigned cell(int x, int y) { return S->vram[0x5000 + (y & 31) * 32 + (x & 31)] & 0x3FF; }

/* The font of the messages and the map's names, and the title's own */
static char letter(unsigned t)
{
	static const char more[] = "!.-,?";
	if (t >= 0x100 && t < 0x11A) return (char)('A' + t - 0x100);
	if (t >= 0x11A && t < 0x11F) return more[t - 0x11A];
	if (t >= 0x122 && t < 0x12C) return (char)('0' + t - 0x122);
	if (t >= 0x164 && t < 0x16B) return (char)('1' + t - 0x164);   /* the map's own */
	if (t >= 0x140 && t < 0x15A) return (char)('a' + t - 0x140);
	return t == 0x15A ? '#' : t == 0x15B ? '(' : t == 0x15C ? ')' : t == 0x15D ? '\'' : ' ';
}
static char title_letter(unsigned t)
{
	static const struct { uint16_t from; char s[12]; } row[] = {{0x16D, "12PLAYERGM"}, {0x12C, "BC"}, {0x12F, "T"}, {0x131, "S"}, {0x82, "IO"}, {0x7C, "D"}, {0x24, "."}, {0, "0123456789"}};
	for (unsigned i = 0; i < sizeof row / sizeof row[0]; i++) if (t >= row[i].from && t < row[i].from + strlen(row[i].s)) return row[i].s[t - row[i].from];
	return ' ';
}

/* A row of them, words where the game has them. Returns how many letters */
static int words(char (*read)(unsigned), int x0, int x1, int y, float up, float h, int part)
{
	char s[33];
	int n = 0, from = x0, some = 0;
	for (int x = x0; x <= x1; x++) {
		const char c = x < x1 ? read(cell(x, y)) : ' ';
		if (c != ' ') { if (!n) from = x; s[n++] = c; some++; }
		if ((c == ' ' && n) || n == 32) {
			s[n] = 0;
			smw_text(s, 4.0f * (float)(2 * from + n), up, h, part);
			n = 0;
		}
	}
	return some;
}

/* ---- Over a level: a message, a line with lives, coins, time and what is in reserve */
bool smw_message(const struct smw_src *src)
{
	S = src;
	if (!S->ram[0x1426]) return false;
	int first = -1, last = 0;
	for (int y = 5; y < 20; y++) for (int x = 6; x < 26; x++) if (letter(cell(x, y)) != ' ') { if (first < 0) first = y; last = y; }
	if (first < 0) return false;
	const float top = 8.0f * (float)first - 12.0f;
	for (int y = first; y <= last; y++) words(letter, 6, 26, y, top + 12.0f * (float)(y - first) + 8.0f, 7.0f, SMW_FIELD);
	const float low = top + 12.0f * (float)(last - first) + 16.0f;
	smw_line(46.0f, top, 210.0f, top, SMW_BACK); smw_line(46.0f, low, 210.0f, low, SMW_BACK);
	smw_line(46.0f, top, 46.0f, low, SMW_BACK); smw_line(210.0f, top, 210.0f, low, SMW_BACK);
	smw_hide(46.0f, top, 210.0f, low);
	return true;
}

static void status(void)
{
	const uint8_t *r = S->ram;
	const float y = 29.0f;
	char s[16];
	snprintf(s, sizeof s, "x%d", (r[0xDBE] & 0x7F) + 1);
	smw_text_l(s, 58.0f, y, 8.0f, SMW_FIELD);
	smw_arc(96.0f, y, 3.6f, 4.0f, 0xFF, SMW_FIELD);
	smw_line(96.0f, y - 1.8f, 96.0f, y + 1.8f, SMW_FIELD);
	snprintf(s, sizeof s, "%d", r[0xDBF] % 100);
	smw_text_l(s, 104.0f, y, 8.0f, SMW_FIELD);
	const int time = 100 * (r[0xF31] % 10) + 10 * (r[0xF32] % 10) + r[0xF33] % 10;
	if (time) {
		snprintf(s, sizeof s, "%d", time);
		smw_text_l(s, 170.0f, y, 8.0f, SMW_FIELD);
	}
	const int spare = r[0xDC2];   /* 1 a mushroom, 2 a flower, 3 a star, 4 a feather */
	if (spare == 1) {
		smw_arc(144.0f, y + 0.5f, 5.0f, 4.5f, SMW_TOP, SMW_OTHERS);
		smw_line(139.0f, y + 0.5f, 149.0f, y + 0.5f, SMW_OTHERS);
		smw_arc(144.0f, y + 1.0f, 2.8f, 3.6f, SMW_BOTTOM, SMW_OTHERS);
	} else if (spare == 2) {
		smw_arc(144.0f, y - 1.5f, 5.0f, 3.0f, 0xFF, SMW_OTHERS);
		smw_line(144.0f, y + 1.5f, 144.0f, y + 5.0f, SMW_OTHERS);
	} else if (spare == 3) smw_text("*", 144.0f, y, 9.0f, SMW_OTHERS);
	else if (spare == 4) {
		smw_line(139.0f, y + 4.5f, 148.0f, y - 4.0f, SMW_OTHERS);
		smw_arc(144.5f, y - 0.5f, 5.0f, 2.8f, 0x3F, SMW_OTHERS);
	}
}

/* ---- The title: its words; behind them the level the game shows itself */
static void title(void)
{
	const float w = 0.5f * smw_text_w("MARIO WORLD", 27.0f) + 3.0f;
	smw_text("SUPER", 128.0f, 48.0f, 23.0f, SMW_OTHERS);
	smw_text("MARIO WORLD", 128.0f, 82.0f, 27.0f, SMW_OTHERS);
	smw_hide(128.0f - w, 33.0f, 128.0f + w, 98.0f);
	if (S->ram[0x100] < 8 || S->ram[0x100] > 0x0A) return;
	int row = 0;
	const int at = S->ram[0x1B92];
	for (int y = 14; y < 24; y++) {
		bool any = false;
		for (int x = 9; x < 27; x++) any |= title_letter(cell(x, y)) != ' ';
		if (!any) continue;
		const float v = 8.0f * (float)y + 4.0f;
		words(title_letter, 9, 27, y, v, 7.5f, row == at ? SMW_HERO : SMW_FIELD);
		if (row == at) {
			smw_line(64.0f, v - 4.0f, 64.0f, v + 4.0f, SMW_HERO);
			smw_line(64.0f, v + 4.0f, 70.0f, v, SMW_HERO);
			smw_line(70.0f, v, 64.0f, v - 4.0f, SMW_HERO);
		}
		smw_hide(60.0f, v - 6.0f, 216.0f, v + 6.0f);
		row++;
	}
}

/* ---- The map's frame: the place's name, the lives */
static void map(void)
{
	char s[24];
	int n = 0;
	for (int x = 9; x < 30; x++) {
		const char c = letter(cell(x, 4));
		if (c != ' ' || n) { if (n < 23) s[n++] = c; }
	}
	while (n && s[n - 1] == ' ') n--;
	s[n] = 0;
	smw_text(s, 138.0f, 30.0f, 9.5f, SMW_OTHERS);
	const float w = n ? 138.0f - 0.5f * smw_text_w(s, 9.5f) : 80.0f;
	snprintf(s, sizeof s, "x%d", (S->ram[0xDBE] & 0x7F) + 1);
	if (w > 50.0f) smw_text(s, w - 18.0f, 30.0f, 8.0f, SMW_FIELD);
}

void smw_menus(const struct smw_src *src, int mode)
{
	S = src;
	if (mode >= 5 && mode <= 0x0A) title();
	else if (mode == 0x0D || mode == 0x0E) map();
	else if (mode == 0x14) status();
}
