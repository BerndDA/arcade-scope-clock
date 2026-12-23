/* Super Mario Kart's scenes beside the race: smkmenus.h */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "scope.h"
#include "smkdrivers.h"
#include "smkmenus.h"

#define TAU 6.2831853f
#define RIGHT (0.25f * TAU)
#define COUNT(a) ((int)(sizeof(a) / sizeof(a)[0]))

static const char *const names[8] = {"MARIO", "LUIGI", "BOWSER", "PRINCESS", "DONKEY KONG JR", "KOOPA TROOPA", "TOAD", "YOSHI"};
static const char *const cups[4] = {"MUSHROOM CUP", "FLOWER CUP", "STAR CUP", "SPECIAL CUP"};
static const char *const classes[3] = {"50cc", "100cc", "150cc"};

#ifdef SMK_TEXT_LIST
struct scope_dl *SMK_TEXT_LIST(void);
#endif
/* ---- Text: the clock's own font, by a list of its own, as shapes */
static void text(const char *s, float x, float y, float h, int part)
{
#ifdef SMK_TEXT_LIST   /* the Pico: a list of the beam's that is free */
	struct scope_dl *const dl = SMK_TEXT_LIST();
#else
	static struct scope_dl own, *const dl = &own;
#endif
	scope_dl_begin(dl, 0.0f, 0.0f);
	scope_dl_round(dl, 0.0f);
	scope_dl_gain(dl, 0.5f, 0.5f);
	scope_text(dl, s, x, y, h);
	for (int i = 0; i < dl->n; i++) {
		const struct scope_orbit *o = &dl->items[i];
		const int sel = SCOPE_MUX_SEL(o->mux);
		float cx, cy, rx, ry;
		scope_orbit_shape(dl, o, &cx, &cy, &rx, &ry);
		if (!o->mask) continue;
		if (sel == SCOPE_MUX_COS) smk_ellipse(cx, cy, rx, ry, o->mask, part);
		else if (sel == SCOPE_MUX_NSIN) smk_line(cx - rx, cy + ry, cx + rx, cy - ry, part);
		else if (sel == SCOPE_MUX_SIN) smk_line(cx - rx, cy - ry, cx + rx, cy + ry, part);
		else smk_line(cx - rx, cy, cx + rx, cy, part);
	}
}

static void text_l(const char *s, float x, float y, float h, int part) { text(s, x + 0.5f * scope_text_width(s, h), y, h, part); }
static void text_r(const char *s, float x, float y, float h, int part) { text(s, x - 0.5f * scope_text_width(s, h), y, h, part); }

static void box(float x0, float x1, float y0, float y1, int part)
{
	smk_line(x0, y0, x1, y0, part);
	smk_line(x1, y0, x1, y1, part);
	smk_line(x1, y1, x0, y1, part);
	smk_line(x0, y1, x0, y0, part);
}

/* ---- The game's letters */
static const char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ?!.,'\"c";   /* its tiles in this order; the c: cc */
#define LETTERS (COUNT(alphabet) - 1)
static uint16_t font[LETTERS][16];
static bool learned;

void smk_learn(const uint8_t *ram, const uint16_t *vram, const struct smk_ppu *p)
{
	if (learned || ram[0x36] != 4 || p->bright < 15) return;
	const uint16_t *f = vram + p->obj[0];
	for (int i = 0; i < LETTERS; i++) {   /* the title's sprites have them, tile 2F is the space */
		uint16_t any = 0;
		for (int k = 0; k < 16; k++) any |= f[16 * i + k];
		if (!any) return;
	}
	for (int k = 0; k < 16; k++) if (f[16 * 0x2F + k]) return;
	memcpy(font, f, sizeof font);
	learned = true;
}

_Static_assert(sizeof font == 2 * SMK_FONT, "smkmenus.h has its size");
void smk_font(uint16_t *f, bool put)
{
	if (put) memcpy(font, f, sizeof font);
	else memcpy(f, font, sizeof font);
	learned |= put;
}

/* 0: not a letter */
static char letter(const uint16_t *vram, unsigned at)
{
	uint16_t t[16], any = 0;
	for (int k = 0; k < 16; k++) any |= t[k] = vram[(at + (unsigned)k) & 0x7FFF];
	if (!any) return ' ';
	for (int i = 0; i < LETTERS; i++) if (!memcmp(t, font[i], sizeof t)) return alphabet[i];
	return 0;
}

/* A row of the small sprites read as text */
struct row { int x, y, known, n; bool cursor; char s[40]; };

static int put(char *s, int n, int size, char c)
{
	if (n < size - 2) {
		s[n++] = c;
		if (c == 'c') s[n++] = c;
	}
	s[n] = 0;
	return n;
}

/* The sprites of the race's upper half. (The chip's own setting is the lower half's by the end of the frame) */
#define LETTER_BANK 0x5000u
static int race_rows(struct row *r, int max, const struct smk_ppu *p, const uint16_t *vram)
{
	int n = 0;
	uint8_t many[256] = {0};
	for (int i = 0; i < 128; i++) many[p->oam[2 * i] >> 8]++;
	for (int y = 8; y < 108 && n < max; y++) {
		if (many[y] < 2) continue;
		int8_t who[32];
		int k = 0;
		for (int i = 0; i < 128 && k < 32; i++)
			if (p->oam[2 * i] >> 8 == y && !(p->high[i / 4] >> 2 * (i % 4) & 3) && !(p->oam[2 * i + 1] >> 14)) who[k++] = (int8_t)i;
		if (k < 2) continue;
		for (int a = 1; a < k; a++) for (int b = a; b > 0 && (p->oam[2 * who[b]] & 0xFF) < (p->oam[2 * who[b - 1]] & 0xFF); b--)
			{ const int8_t t = who[b]; who[b] = who[b - 1]; who[b - 1] = t; }
		struct row q = {.x = p->oam[2 * who[0]] & 0xFF, .y = y, .n = k};
		int len = 0, last = q.x - 8;
		for (int i = 0; i < k; i++) {
			const int x = p->oam[2 * who[i]] & 0xFF;
			for (int g = last + 12; g <= x && len; g += 8) len = put(q.s, len, COUNT(q.s), ' ');
			last = x;
			const char c = letter(vram, LETTER_BANK + 16u * (p->oam[2 * who[i] + 1] & 0xFF));
			if (c > ' ') q.known++;
			if (!c && !i) { q.cursor = true; continue; }
			len = put(q.s, len, COUNT(q.s), c ? c : '-');
		}
		if (q.known >= 2 && 3 * q.known >= q.n) r[n++] = q;
	}
	return n;
}

/* A choice's sprites from the game's own table in RAM: there the tile is the letter */
static int ram_rows(struct row *r, int max, const uint8_t *oam)
{
	int n = 0;
	uint8_t many[256] = {0};
	for (int i = 0; i < 128; i++) many[oam[4 * i + 1]]++;
	for (int y = 8; y < 224 && n < max; y++) {
		if (!many[y]) continue;
		struct row q = {.x = 0, .y = y};
		int len = 0, last = -1, pal = -1;
		for (;;) {   /* from left to right */
			int k = -1;
			for (int i = 0; i < 128; i++)
				if (oam[4 * i + 1] == y && oam[4 * i] > last && (k < 0 || oam[4 * i] < oam[4 * k])) k = i;
			if (k < 0) break;
			const int x = oam[4 * k], t = oam[4 * k + 2], c = oam[4 * k + 3] >> 1 & 7;
			const bool mark = t == 0xE5;
			if (q.n && (mark || x > last + 20 || c != pal || q.cursor)) {   /* another column */
				if (q.known > 1 && n < max) r[n++] = q;
				q = (struct row){.x = x, .y = y};
				len = 0;
			}
			if (mark) {   /* a sign before the next one */
				last = x;
				pal = -1;
				q.x = x;
				for (int i = 0; i < 128; i++) if (oam[4 * i + 1] == y && oam[4 * i] > x && oam[4 * i] <= x + 16) pal = oam[4 * i + 3] >> 1 & 7;
				struct row m = {.x = x + 8, .y = y};
				/* read on, marked */
				int e = x, l = 0;
				for (;;) {
					int j = -1;
					for (int i = 0; i < 128; i++)
						if (oam[4 * i + 1] == y && oam[4 * i] > e && (j < 0 || oam[4 * i] < oam[4 * j])) j = i;
					if (j < 0 || (m.n && oam[4 * j] > e + 20)) break;
					if (!m.n) m.x = oam[4 * j]; else if (oam[4 * j] > e + 10) l = put(m.s, l, COUNT(m.s), ' ');
					e = oam[4 * j];
					l = put(m.s, l, COUNT(m.s), oam[4 * j + 2] < LETTERS ? alphabet[oam[4 * j + 2]] : '-');
					m.n++;
					last = e;
				}
				m.cursor = true;
				if (m.n && n < max) r[n++] = m;
				q = (struct row){.x = 0, .y = y};
				len = 0;
				continue;
			}
			if (!q.n) q.x = x;
			else if (x > last + 10) len = put(q.s, len, COUNT(q.s), ' ');
			if (t < LETTERS) q.known++;
			len = put(q.s, len, COUNT(q.s), t < LETTERS ? alphabet[t] : t == 0x28 ? '\'' : t == 0x29 ? '"' : '-');
			q.n++;
			last = x;
			pal = c;
		}
		if (q.known > 1 && n < max) r[n++] = q;
	}
	return n;
}

/* ---- Things the scenes share */
static float frac(float x) { return x - floorf(x); }

static void hero_mark(float x, float y, float h, int part)   /* the choice's mushroom */
{
	smk_strokes(smk_items[0], x, y, h, 1.0f, part);
}

static void flower(float x, float y, float h, int part)   /* in the items' units: +-16 */
{
	smk_ellipse(x, y + 5.0f * h, 10.0f * h, 8.0f * h, 0xFF, part);
	smk_ellipse(x, y + 5.0f * h, 6.0f * h, 4.5f * h, 0xFF, part);
	for (int k = -1; k <= 1; k += 2) {
		smk_line(x + 2.0f * (float)k * h, y + 4.0f * h, x + 2.0f * (float)k * h, y + 7.0f * h, part);
		smk_ellipse(x + 5.0f * (float)k * h, y - 11.0f * h, 5.0f * h, 3.0f * h, 0xFF, part);
	}
	smk_line(x, y - 3.0f * h, x, y - 15.0f * h, part);
}

static void cup_sign(int cup, float x, float y, float h, int part)
{
	if (cup == 1) flower(x, y, h, part);
	else smk_strokes(smk_items[cup == 2 ? 2 : cup == 3 ? 8 : 0], x, y, h, 1.0f, part);
}

static void cloud(float x, float y, float s, int part)
{
	smk_ellipse(x - 0.9f * s, y, 0.5f * s, 0.4f * s, 0x0F, part);
	smk_ellipse(x, y, 0.55f * s, 0.8f * s, 0x0F, part);
	smk_ellipse(x + 0.9f * s, y, 0.5f * s, 0.4f * s, 0x0F, part);
	smk_line(x - 1.4f * s, y, x + 1.4f * s, y, part);
}

static void checkers(float x0, float x1, float y, float s, int part)   /* the finish line: two rows of small squares */
{
	const int n = (int)((x1 - x0) / s);
	smk_line(x0, y, x1, y, part);
	smk_line(x0, y - 2.0f * s, x1, y - 2.0f * s, part);
	for (int i = 0; i < n; i++) {
		const float x = x0 + (float)i * s, m = y - ((i & 1) ? 1.5f : 0.5f) * s;
		smk_line(x + 0.15f * s, m, x + 0.85f * s, m, part);
	}
}

/* All eight, one behind the other, for ever; speed: units a frame */
static const uint8_t order[8] = {SMK_MARIO, SMK_LUIGI, SMK_PEACH, SMK_YOSHI, SMK_TOAD, SMK_DK, SMK_KOOPA, SMK_BOWSER};
static void parade(unsigned t, float y, float unit, float step, float speed)
{
	const float all = 8.0f * step;
	for (int i = 0; i < 8; i++) {
		const float x = all * frac(((float)t * speed - (float)i * step) / all + 0.5f) - 0.5f * all;
		if (fabsf(x) > 1.3f + 18.0f * unit) continue;
		const float up = fabsf(sinf((float)t * 0.11f + 1.7f * (float)i)) * 1.5f * unit;   /* the road is bumpy */
		smk_kart_at(x, y + up, unit, RIGHT, order[i], SMK_OTHERS);
	}
}

/* ---- The title, and its questions */
static bool won150;
static void title(const uint8_t *ram, const struct smk_ppu *p, unsigned t)
{
	const int question = ram[0x80];   /* 0: none yet, 4: the class */
	struct { int y, n; } row[8];
	int rows = 0;
	for (int i = 0; i < 128 && question; i++) {   /* the questions: small sprites between the logo and the ground */
		const int y = p->oam[2 * i] >> 8, x = p->oam[2 * i] & 0xFF, tile = p->oam[2 * i + 1] & 0x1FF;
		if (p->high[i / 4] >> 2 * (i % 4) & 3 || y < 112 || y > 200 || x < 64 || x > 192 || (tile >= 0x30 && tile != 0x9D && tile != 0x7D)) continue;
		int k = 0;
		while (k < rows && row[k].y != y) k++;
		if (k == rows) { if (rows == 8) continue; row[rows].y = y; row[rows++].n = 0; }
		row[k].n++;
	}
	int lines = 0;
	for (int k = 0; k < rows; k++) if (row[k].n > 2) row[lines++] = row[k];
	for (int a = 1; a < lines; a++) for (int b = a; b > 0 && row[b].y < row[b - 1].y; b--) { const int y = row[b].y; row[b].y = row[b - 1].y; row[b - 1].y = y; }

	/* 150cc waits there from the start, hidden, until it is won: then the game can choose it */
	if (question == 4 && lines == 3 && ram[0x30] != 4 && !won150) lines = 2;
	else if (question == 4 && lines == 3) won150 = true;

	text("SUPER", 0.0f, 0.86f, 0.15f, SMK_OTHERS);
	text("MARIO KART", 0.0f, 0.60f, 0.24f, SMK_HERO);
	box(-1.0f, 1.0f, 0.44f, 1.0f, SMK_BACK);
	smk_hide(-1.0f, 1.0f, 0.44f, 1.0f);
	const float ground = -0.36f;
	parade(t, -0.90f, 0.0145f, 0.62f, 0.0065f);
	smk_line(-1.3f, -0.91f, 1.3f, -0.91f, SMK_BACK);
	for (int i = 0; i < 4; i++) {   /* the road goes by */
		const float x = 2.6f * frac((float)i * 0.25f - (float)t * 0.0022f) - 1.3f;
		smk_line(x, -1.0f, x + 0.25f, -1.0f, SMK_BACK);
	}
	if (lines) {
		const float step = 0.145f, top = 0.27f;
		for (int k = 0; k < lines; k++) {
			char s[40], picked[8] = "";
			int len = 0, last = -1, x0 = 0, np = 0;
			bool cursor = false, in = false;
			for (;;) {
				int j = -1;
				for (int i = 0; i < 128; i++) {
					const int x = p->oam[2 * i] & 0xFF, tile = p->oam[2 * i + 1] & 0x1FF;
					if (p->oam[2 * i] >> 8 == row[k].y && !(p->high[i / 4] >> 2 * (i % 4) & 3) && x > last && (tile < 0x30 || tile == 0x9D || tile == 0x7D) && (j < 0 || x < (p->oam[2 * j] & 0xFF))) j = i;
				}
				if (j < 0) break;
				const int x = p->oam[2 * j] & 0xFF, tile = p->oam[2 * j + 1] & 0x1FF;
				if (tile == 0x9D) { cursor = true; last = x; continue; }
				if (tile == 0x7D) { in = !in && !(p->oam[2 * j + 1] & 0x4000); if (len && in) len = put(s, len, COUNT(s), ' '); last = x; continue; }
				if (!len) x0 = x;
				else if (x > last + 12 && s[len - 1] != ' ') len = put(s, len, COUNT(s), ' ');
				last = x;
				const char c = tile < LETTERS ? alphabet[tile] : ' ';
				len = put(s, len, COUNT(s), c);
				if (in && np < 7) { picked[np++] = c; picked[np] = 0; }
			}
			(void)x0;
			const float y = top - step * (float)k;
			if (np) {   /* yes or no */
				const bool yes = picked[0] == 'Y';
				text("YES", -0.18f, y, 0.085f, yes ? SMK_HERO : SMK_BACK);
				text("NO", 0.18f, y, 0.085f, yes ? SMK_BACK : SMK_HERO);
				hero_mark(yes ? -0.36f : 0.05f, y, 0.0035f, SMK_HERO);
			} else {
				text(s, 0.0f, y, 0.085f, cursor ? SMK_HERO : SMK_BACK);
				if (cursor) hero_mark(-0.5f * scope_text_width(s, 0.085f) - 0.12f, y, 0.0035f, SMK_HERO);
			}
		}
		smk_hide(-0.62f, 0.62f, top - step * (float)lines + 0.03f, 0.44f);
	} else if (t / 32 & 1) {
		text("PUSH B", 0.0f, 0.10f, 0.11f, SMK_FIELD);
		smk_hide(-0.35f, 0.35f, 0.0f, 0.2f);
	}
	/* the country behind */
	static const struct { float x, w, h; } hill[] = {{-0.95f, 0.38f, 0.42f}, {-0.45f, 0.30f, 0.24f}, {0.55f, 0.34f, 0.28f}, {1.02f, 0.27f, 0.48f}};
	for (int i = 0; i < COUNT(hill); i++) {
		smk_ellipse(hill[i].x, ground, fminf(hill[i].w, 1.29f - fabsf(hill[i].x)), hill[i].h, 0x0F, SMK_BACK);
		for (int k = 0; k < 2; k++) smk_line(hill[i].x + 0.05f * (float)k, ground + 0.6f * hill[i].h, hill[i].x + 0.05f * (float)k, ground + 0.6f * hill[i].h + 0.05f, SMK_BACK);
	}
	smk_line(-1.3f, ground, 1.3f, ground, SMK_BACK);
	cloud(2.2f * frac((float)t * 0.0002f + 0.05f) - 1.1f, 0.28f, 0.11f, SMK_BACK);
	cloud(2.2f * frac((float)t * 0.0003f + 0.85f) - 1.1f, 0.16f, 0.08f, SMK_BACK);
}

/* ---- The drivers */
static const uint8_t board[8] = {SMK_MARIO, SMK_PEACH, SMK_BOWSER, SMK_KOOPA, SMK_LUIGI, SMK_YOSHI, SMK_DK, SMK_TOAD};
static void drivers(const uint8_t *ram, unsigned t)
{
	const bool two = ram[0x2E] == 0;
	const int pick[2] = {ram[0x66] >> 1 & 7, ram[0x68] >> 1 & 7}, state[2] = {ram[0x70], ram[0x72]};   /* 0 looks, 1 OK?, 2 OK */

	text("CHOOSE YOUR DRIVER", 0.0f, 0.93f, 0.10f, SMK_FIELD);
	for (int k = 0; k < (two ? 2 : 1); k++) {
		const float x = two ? (k ? 0.55f : -0.55f) : 0.0f, tx = two ? x : 0.72f;
		const int who = board[pick[k]];
		const char *const name = names[who];
		/* he turns on a stage; when it is sure, he looks at you and hops */
		const float turn = state[k] == 2 ? 0.5f * TAU : 0.5f * TAU + (float)t * 0.035f;
		smk_kart_at(x, -0.84f + (state[k] == 2 ? 0.07f * fabsf(sinf((float)t * 0.2f)) : 0.0f), 0.021f, turn, who, SMK_HERO);
		char s[8];
		snprintf(s, sizeof s, "%dP %s", k + 1, state[k] == 2 ? "OK!" : state[k] == 1 ? "OK?" : "");
		if (two) {
			text(name, tx, -0.98f, 0.07f, SMK_FIELD);
			text(s, x + (k ? 0.52f : -0.52f), -0.35f, 0.08f, SMK_FIELD);
		} else {
			text(name, tx, -0.52f, name[8] ? 0.075f : 0.11f, SMK_FIELD);
			text(s, -0.72f, -0.52f, 0.11f, SMK_FIELD);
		}
		smk_ellipse(x, -0.84f, 0.42f, 0.09f, 0xFF, SMK_BACK);
	}
	for (int i = 0; i < 8; i++) {
		const float x = -0.84f + 0.56f * (float)(i & 3), y = i < 4 ? 0.43f : -0.05f;
		const bool mine = i == pick[0] || (two && i == pick[1]);
		if (mine) box(x - 0.25f, x + 0.25f, y - 0.04f, y + 0.40f, SMK_HERO);
		smk_kart_at(x, y, 0.0112f, RIGHT, board[i], mine ? SMK_HERO : two ? SMK_BACK : SMK_OTHERS);
	}
}

/* ---- The cup */
static void cup(const uint8_t *ram, unsigned t)
{
	const int pick = ram[0x150] & 3, n = pick == 3 ? 4 : 3;
	const float y0 = 0.30f, step = n == 4 ? 0.24f : 0.29f;
	char s[16];
	snprintf(s, sizeof s, "%s CLASS", classes[ram[0x30] >> 1 < 3 ? ram[0x30] >> 1 : 2]);
	text(s, 0.0f, 0.50f, 0.075f, SMK_FIELD);
	for (int i = 0; i < n; i++) {
		const float y = y0 - 0.06f - step * (float)i;
		const bool on = i == pick;
		cup_sign(i, -0.55f, y, on ? 0.0072f + 0.0008f * sinf((float)t * 0.15f) : 0.0055f, on ? SMK_HERO : SMK_BACK);
		text_l(cups[i], -0.38f, y, 0.095f, on ? SMK_HERO : SMK_BACK);
	}
	/* round it, the eight on their way */
	for (int i = 7; i >= 0; i--) {   /* (they don't touch each other) */
		const float a = -(float)t * 0.012f - (float)i * TAU / 8.0f, x = 1.02f * cosf(a), y = 0.80f * sinf(a);
		smk_kart_at(x, y - 0.10f, 0.0095f, atan2f(1.02f * sinf(a), -0.80f * cosf(a)), order[i], SMK_OTHERS);
	}
}

/* ---- Results and standings: the game's text layer */
static int driver_of(const char *s)
{
	for (int i = 0; i < 8; i++) if (!strncmp(s, names[i], 3)) return i;
	return -1;
}

static void table(const uint8_t *ram, const struct smk_ppu *p, const uint16_t *vram, unsigned t)
{
	const int hero = ram[0x1012] >> 1 & 7, second = ram[0x2E] ? hero : ram[0x1112] >> 1 & 7;
	bool times = false;
	int n = 0;
	for (int r = 0; r < 28; r++) {
		char s[40] = "", *name, *value;
		int len = 0;
		for (int c = 1; c < 31; c++) {
			const unsigned k = vram[(p->bg[2].map + 32u * (unsigned)r + (unsigned)c) & 0x7FFF] & 0x3FF;
			const char l = k < (unsigned)LETTERS ? alphabet[k] : ' ';
			if (l == ' ' && (!len || s[len - 1] == ' ')) continue;
			len = put(s, len, COUNT(s), l);
		}
		while (len && s[len - 1] == ' ') s[--len] = 0;
		if (len > 40 || len < 6) continue;
		if (r < 9) {   /* 50cc MUSHROOM CUP ROUND 1 */
			text(s, 0.0f, 0.73f, 0.065f, SMK_FIELD);
			continue;
		}
		if (s[0] < '1' || s[0] > '8' || s[1] != ' ' || n == 8) continue;
		name = s + 2;
		const int who = driver_of(name);
		if (who < 0) continue;
		value = name + strlen(names[who]);
		while (*value == ' ') value++;
		if (strchr(value, '"')) times = true;
		const float y = 0.545f - 0.197f * (float)n, in = fmaxf(0.0f, 1.0f - ((float)t - 5.0f * (float)n) / 25.0f);
		const int part = who == hero || who == second ? SMK_HERO : SMK_OTHERS;
		const char rank[2] = {s[0], 0};
		char v[24];
		snprintf(v, sizeof v, "%s", value);
		char *plus = strchr(v, ' ');   /* 03 3: points, and what has just come */
		if (plus) *plus++ = 0;
		text(rank, -1.10f, y, 0.085f, part);
		smk_kart_at(-0.86f + 2.3f * in, y - 0.072f, 0.0055f, RIGHT * (1.0f + 2.0f * in), who, part);
		text_l(names[who], -0.64f, y, 0.075f, part);
		text_r(v, 0.92f, y, 0.075f, part);
		if (plus) {
			char add[8];
			snprintf(add, sizeof add, "+%.4s", plus);
			text_l(add, 0.98f, y, 0.055f, SMK_FIELD);
		}
		n++;
	}
	text(times || !n ? "RESULTS" : "STANDINGS", 0.0f, 0.92f, 0.13f, SMK_HERO);
	checkers(-1.05f, -0.55f, 0.97f, 0.05f, SMK_BACK);
	checkers(0.55f, 1.05f, 0.97f, 0.05f, SMK_BACK);
}

/* ---- The course: its map turns as a model on a table */
static void courses(const uint8_t *ram, const struct smk_track *track, unsigned t)
{
	struct row r[16];
	int n = ram_rows(r, 16, ram + 0x200);
	const bool best = n && r[0].y == 16;   /* a course is chosen: its name and its best times */
	if (!best) text("COURSE SELECT", 0.0f, 0.93f, 0.10f, SMK_FIELD);
	for (int i = 0; i < n; i++) {
		if (r[i].y > 108) continue;
		if (best && r[i].y == 16) { text(r[i].s, 0.0f, 0.93f, 0.10f, SMK_HERO); continue; }
		const float y = 0.77f - 0.0093f * (float)(r[i].y - 32), x = -1.12f + 0.0105f * (float)(r[i].x - 24);
		if (!best && r[i].x >= 112) {
			text_l(r[i].s, 0.02f, y, 0.07f, r[i].cursor ? SMK_HERO : SMK_BACK);
			if (r[i].cursor) smk_kart_at(-0.10f, y - 0.045f, 0.0048f, RIGHT, ram[0x1012] >> 1 & 7, SMK_HERO);
		} else text_l(r[i].s, x, y, 0.07f, best ? SMK_FIELD : SMK_BACK);
	}
	/* the lower half: what is chosen, or yes and no */
	n = ram_rows(r, 16, ram + 0x400);
	for (int i = 0; i < n; i++) {
		if (r[i].y < 110 || r[i].y > 130) continue;
		const bool ask = r[0].s[0] == 'I';
		if (!ask) continue;   /* (the course's name again) */
		text_l(r[i].s, -1.0f + 0.0105f * (float)(r[i].x - 24), 0.05f, 0.08f, !i ? SMK_FIELD : r[i].cursor ? SMK_HERO : SMK_BACK);
		if (r[i].cursor) hero_mark(-1.1f + 0.0105f * (float)(r[i].x - 24), 0.05f, 0.0035f, SMK_HERO);
	}
	if (!track || !track->n) return;
	const float a = 0.5f * sinf((float)t * 0.008f), c = cosf(a), s = sinf(a);
	for (int i = 0; i < track->n; i++) {
		const int kind = track->line[i].kind;
		if (kind != SMK_ROAD && kind != SMK_START) continue;
		const float *x = track->x + track->line[i].from, *y = track->y + track->line[i].from;
		float x0 = x[0], x1 = x[0], y0 = y[0], y1 = y[0];
		for (int j = 1; j < track->line[i].n; j++) {
			x0 = fminf(x0, x[j]); x1 = fmaxf(x1, x[j]);
			y0 = fminf(y0, y[j]); y1 = fmaxf(y1, y[j]);
		}
		if (kind == SMK_ROAD && x1 - x0 < 70.0f && y1 - y0 < 70.0f) continue;   /* a panel or an arrow, not the road's edge */
		float px = 0.0f, py = 0.0f;
		for (int j = 0; j < track->line[i].n; j++) {
			const float u = (x[j] - 512.0f) / 512.0f, v = (512.0f - y[j]) / 512.0f;
			const float across = c * u - s * v, away = s * u + c * v, k = 1.12f / (1.6f + 0.5f * away);
			const float qx = 1.35f * k * across, qy = -0.50f + 0.46f * k * away;
			if (j) smk_line(px, py, qx, qy, kind == SMK_START ? SMK_HERO : SMK_FIELD);
			px = qx;
			py = qy;
		}
	}
}

/* ---- The winners */
static void fish(float x, float y, float s, float tilt)   /* the big Cheep Cheep, a balloon */
{
	smk_ellipse(x - 0.42f * s, y + 0.30f * s, 0.17f * s, 0.24f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x - 0.80f * s, y + 0.25f * s, 0.15f * s, 0.22f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x - 0.45f * s, y + 0.27f * s, 0.05f * s, 0.08f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x - 0.80f * s, y + 0.22f * s, 0.05f * s, 0.08f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x - 0.62f * s, y - 0.18f * s, 0.26f * s, 0.22f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x - 0.62f * s, y - 0.18f * s, 0.13f * s, 0.10f * s, 0xFF, SMK_FIELD);
	smk_hide(x - 0.90f * s, x - 0.28f * s, y - 0.36f * s, y + 0.48f * s);
	smk_ellipse(x, y, s, 0.95f * s, 0xFF, SMK_FIELD);
	smk_ellipse(x, y - 0.35f * s, 0.80f * s, 0.25f * s, 0xF0, SMK_BACK);
	static const float fin[] = {-0.45f, 0.86f, -0.30f, 1.30f, -0.05f, 1.18f, 0.12f, 1.38f, 0.32f, 1.12f, 0.55f, 1.18f, 0.62f, 0.74f};
	static const float tail[] = {0.96f, 0.18f, 1.32f, 0.45f, 1.45f, 0.20f, 1.30f, 0.0f, 1.42f, -0.28f, 1.22f, -0.42f, 0.96f, -0.18f};
	static const float side[] = {0.25f, 0.10f, 0.72f, 0.18f, 0.62f, -0.02f, 0.72f, -0.18f, 0.50f, -0.22f, 0.25f, -0.10f};
#define PATH(p, wag) for (int i = 2; i < COUNT(p); i += 2) smk_line(x + p[i - 2] * s, y + p[i - 1] * s + (wag) * (p[i - 2] - 0.9f), x + p[i] * s, y + p[i + 1] * s + (wag) * (p[i] - 0.9f), SMK_FIELD)
	PATH(fin, 0.0f);
	PATH(tail, tilt);
	PATH(side, 0.0f);
#undef PATH
}

static void trophy(float x, float y, float s, int part)
{
	smk_ellipse(x, y, 0.5f * s, 0.12f * s, 0xFF, part);
	smk_ellipse(x, y, 0.5f * s, 0.75f * s, 0xF0, part);
	smk_ellipse(x - 0.55f * s, y - 0.25f * s, 0.18f * s, 0.2f * s, 0xC3, part);
	smk_ellipse(x + 0.55f * s, y - 0.25f * s, 0.18f * s, 0.2f * s, 0x3C, part);
	smk_line(x, y - 0.75f * s, x, y - 1.05f * s, part);
	smk_line(x - 0.35f * s, y - 1.05f * s, x + 0.35f * s, y - 1.05f * s, part);
}

static void winners(const uint8_t *ram, unsigned t)
{
	/* by their points; the hero's number is 0 */
	int by[8];
	for (int i = 0; i < 8; i++) {
		by[i] = i;
#define PTS(i) (ram[0x10F0 + 0x100 * (i)] | ram[0x10F1 + 0x100 * (i)] << 8)
		for (int k = i; k > 0 && PTS(by[k]) > PTS(by[k - 1]); k--) { const int m = by[k]; by[k] = by[k - 1]; by[k - 1] = m; }
	}
	int place = 0;
	while (by[place] != 0) place++;
	static const float px[3] = {0.0f, -0.52f, 0.52f}, top[3] = {-0.42f, -0.60f, -0.70f};
	const bool party = t > 300;
	for (int k = 0; k < 3; k++) {
		const int who = ram[0x1012 + 0x100 * by[k]] >> 1 & 7;
		const float hop = party ? 0.06f * fabsf(sinf((float)t * 0.16f + (float)k)) * (k ? 0.5f : 1.0f) : 0.0f;
		const float turn = 0.5f * TAU + (party && !k ? 0.6f * sinf((float)t * 0.05f) : 0.0f);
		smk_kart_at(px[k], top[k] + hop, 0.0125f, turn, who, by[k] ? SMK_OTHERS : SMK_HERO);
		smk_strokes(smk_digits[k + 1], px[k], top[k] - 0.20f, 0.007f, 1.0f, SMK_FIELD);
		box(px[k] - 0.26f, px[k] + 0.26f, -0.95f, top[k], SMK_FIELD);
		smk_hide(px[k] - 0.26f, px[k] + 0.26f, -0.95f, top[k]);
	}
	/* the cup comes down before the first one; then there is a party */
	const float fall = fminf(1.0f, fmaxf(0.0f, ((float)t - 200.0f) / 160.0f));
	if (fall > 0.0f && fall < 1.0f) trophy(0.0f, 1.0f - 1.0f * fall, 0.13f, SMK_HERO);
	const float fx = 0.0035f * fmaxf(0.0f, 330.0f - (float)t);
	if (t < 520) {   /* the fish waits, then up and away */
		const float up = t > 420 ? 0.00025f * (float)((t - 420) * (t - 420)) : 0.0f;
		fish(fmaxf(0.0f, fx - 0.35f) + 0.05f, 0.42f + 0.03f * sinf((float)t * 0.05f) + up, 0.38f, 0.10f * sinf((float)t * 0.12f) * 0.38f);
	} else {
		static const char *const metal[3] = {"GOLD", "SILVER", "BRONZE"};
		char s[48];
		const int c = ram[0x150] & 3;
		const char *const name = names[ram[0x1012] >> 1 & 7];
		text("CONGRATULATIONS", 0.0f, 0.82f, fminf(0.15f, 0.0025f * (float)(t - 519)), SMK_HERO);
		snprintf(s, sizeof s, "%s %s", classes[ram[0x30] >> 1 < 3 ? ram[0x30] >> 1 : 2], cups[c]);
		if (t > 600) text(s, 0.0f, 0.60f, 0.08f, SMK_FIELD);
		if (place < 3) snprintf(s, sizeof s, "%s WINS THE %s", name, metal[place]);
		else snprintf(s, sizeof s, "%s: PLACE %d", name, place + 1);
		if (t > 660) text(s, 0.0f, 0.44f, 0.08f, SMK_FIELD);
		if (place < 3) { trophy(-1.0f, 0.60f, 0.14f, SMK_HERO); trophy(1.0f, 0.60f, 0.14f, SMK_HERO); }
	}
	if (t > 200) for (int i = 0; i < 26; i++) {   /* confetti */
		const float f = (float)i, v = 0.0022f + 0.0014f * frac(f * 0.377f);
		const float y = 1.04f - 2.08f * frac(f * 0.618f + (float)(t - 200) * v * 0.5f), x = 2.5f * frac(f * 0.271f + 0.13f) - 1.25f + 0.05f * sinf((float)t * 0.05f + f);
		const float a = (float)t * 0.12f + f;
		if (t < 300 && y < 1.04f - 0.02f * (float)(t - 200)) continue;
		smk_line(x - 0.022f * cosf(a), y - 0.022f * sinf(a), x + 0.022f * cosf(a), y + 0.022f * sinf(a), SMK_OTHERS);
	}
	smk_line(-1.3f, -0.95f, 1.3f, -0.95f, SMK_BACK);
	smk_ellipse(-0.85f, -0.40f, 0.35f, 0.16f, 0x0F, SMK_BACK);
	smk_ellipse(0.90f, -0.40f, 0.38f, 0.26f, 0x0F, SMK_BACK);
	smk_line(-1.3f, -0.40f, 1.3f, -0.40f, SMK_BACK);
}

/* ---- Between two screens: the hero is on the way */
static void between(const uint8_t *ram, unsigned t)
{
	smk_kart_at(3.4f * frac((float)t / (float)SMK_PASS) - 1.7f, -0.12f, 0.016f, RIGHT, ram[0x1012] >> 1 & 7, SMK_HERO);
	smk_line(-1.3f, -0.13f, 1.3f, -0.13f, SMK_BACK);
	for (int i = 0; i < 4; i++) {
		const float x = 2.6f * frac((float)i * 0.25f - (float)t * 0.02f) - 1.3f;
		smk_line(x, -0.22f, x + 0.25f, -0.22f, SMK_BACK);
	}
}

#define ROUND 0.80f   /* the round screen: all of it smaller */
static int fit(struct smk_shape *s, int n, bool wide)
{
	for (int i = 0; i < n && !wide; i++) for (int k = 0; k < 4; k++) s[i].v[k] *= ROUND;
	return n;
}

int smk_menu(const uint8_t *ram, const struct smk_ppu *p, const uint16_t *vram, const struct smk_track *track,
             unsigned t, bool wide, struct smk_shape *out, int max)
{
	smk_begin(out, max, 1.3f, 1.04f);
	switch (p->bright || ram[0x36] == 0x16 ? ram[0x36] : 0)   /* (0x16: its lower half ends dark) */ {
	case 0x04: title(ram, p, t); break;
	case 0x06: drivers(ram, t); break;
	case 0x08: cup(ram, t); break;
	case 0x0A: table(ram, p, vram, t); break;
	case 0x16: courses(ram, track, t); break;
	case 0x18: winners(ram, t); break;
	default: between(ram, t);
	}
	return fit(out, smk_end(), wide);
}

int smk_between(const uint8_t *ram, unsigned t, bool wide, struct smk_shape *out, int max)
{
	smk_begin(out, max, 1.3f, 1.04f);
	between(ram, t);
	return fit(out, smk_end(), wide);
}

/* ---- Over the race */
#define OVER 700
static struct smk_shape over[OVER];
static int n_over;

/* Lakitu on his cloud, about 0.3 high */
static void lakitu(float x, float y, unsigned t)
{
	const float bob = 0.008f * sinf((float)t * 0.1f);
	y += bob;
	for (int k = -1; k <= 1; k += 2) {
		smk_ellipse(x + 0.032f * (float)k, y + 0.155f, 0.027f, 0.034f, 0xFF, SMK_OTHERS);   /* his glasses */
		smk_ellipse(x + 0.030f * (float)k, y + 0.150f, 0.007f, 0.012f, 0xFF, SMK_OTHERS);
		smk_line(x + 0.035f * (float)k, y + 0.215f, x + 0.055f * (float)k, y + 0.245f, SMK_OTHERS);
		smk_ellipse(x + 0.075f * (float)k, y - 0.03f, 0.055f, 0.045f, k < 0 ? 0xC3 : 0x3C, SMK_FIELD);
	}
	smk_line(x, y + 0.215f, x, y + 0.260f, SMK_OTHERS);
	smk_ellipse(x, y + 0.14f, 0.075f, 0.075f, 0xFF, SMK_OTHERS);
	smk_ellipse(x, y + 0.115f, 0.030f, 0.020f, 0xF0, SMK_OTHERS);
	smk_ellipse(x, y + 0.02f, 0.085f, 0.055f, 0x0F, SMK_FIELD);
	smk_ellipse(x, y - 0.06f, 0.085f, 0.035f, 0xF0, SMK_FIELD);
	for (int k = -1; k <= 1; k += 2) smk_line(x + 0.025f * (float)k, y - 0.025f, x + 0.025f * (float)k, y - 0.005f, SMK_FIELD);
}

static void flag(float x, float y, unsigned t)
{
	const float w = 0.018f * sinf((float)t * 0.25f);
	smk_line(x, y, x, y + 0.24f, SMK_OTHERS);
	smk_line(x, y + 0.24f, x + 0.17f, y + 0.24f + w, SMK_OTHERS);
	smk_line(x, y + 0.12f, x + 0.17f, y + 0.12f + w, SMK_OTHERS);
	smk_line(x + 0.17f, y + 0.12f + w, x + 0.17f, y + 0.24f + w, SMK_OTHERS);
	for (int i = 0; i < 8; i++) {   /* its dark squares */
		if ((i ^ i >> 2) & 1) continue;
		const float a = x + 0.0425f * (float)(i & 3), b = y + (i >> 2 ? 0.21f : 0.15f) + w * (0.25f * (float)(i & 3) + 0.12f);
		smk_line(a + 0.006f, b, a + 0.037f, b, SMK_OTHERS);
	}
}

void smk_over(const uint8_t *ram, const struct smk_ppu *p, const uint16_t *vram, unsigned t, bool wide)
{
	struct { float x0, x1, y0, y1; } free[10];
	int frees = 0;
#define FREE(a, b, c, d) do { if (frees < COUNT(free)) { free[frees].x0 = a; free[frees].x1 = b; free[frees].y0 = c; free[frees++].y1 = d; } } while (0)
	const float side = wide ? 1.0f : 0.80f;   /* the round screen's edge */

	smk_begin(over, OVER, 1.3f, 1.3f);
	/* The sprites that say what is going on */
	bool round = false, flagged = false, out_of_it = false;
	int lights = 0, red = 0, green = 0, listed = 0, ly = 300;
	for (int i = 0; i < 128; i++) {
		const int y = p->oam[2 * i] >> 8, x = p->oam[2 * i] & 0xFF, tile = p->oam[2 * i + 1] & 0x1FF, top = p->oam[2 * i + 1] >> 8;
		const int h = p->high[i / 4] >> 2 * (i % 4) & 3;
		if (y >= 112 || h & 1) continue;
		if (h & 2) {
			if (tile == 0x100 && y >= 40 && y < 60) round = true;
			if (x == 8 && tile >= 0x140 && tile < 0x148 && tile - 0x140 >= listed) listed = tile - 0x13F;
			if (top == 0x6A && tile == 0x40) { if (y < ly) ly = y; }
			if (top == 0x6A && (tile == 0x4A || tile == 0x42) && y < ly) ly = y;
			if (top == 0x6A && (tile == 0x6C || tile == 0x6E || tile == 0x8C || tile == 0x8E)) flagged = true;
		} else {
			if (top == 0x28 && tile >= 0xFB && tile <= 0xFE && x > 55 && x < 72) { lights++; red += tile == 0xFE; green += tile == 0xFC; }
			if (tile >= 0x1E6 && tile <= 0x1F7 && top == 0x3B) out_of_it = true;
		}
	}
	/* The places of those who are home, the game's own list: the driver in the kart beside the number */
	const int home = listed ? ram[0x12E] >> 1 : 0;
	for (int k = 0; k < home && k < 8; k++) {
		const int who = ram[0x130 + 2 * k] >> 1 & 7;
		const float y = 0.02f - 0.128f * (float)k, x = -1.18f * side + (wide ? 0.0f : fmaxf(0.0f, (float)(k - 4)) * 0.07f);
		const int part = who == (ram[0x1012] >> 1 & 7) ? SMK_HERO : SMK_OTHERS;
		smk_strokes(smk_digits[k + 1], x, y - 0.045f, 0.0042f, 1.0f, part);
		smk_kart_at(x + 0.17f, y - 0.055f, 0.0042f, 0.5f * TAU, who, part);
		if (k == home - 1 || k == 7) FREE(-1.3f, x + 0.27f, y - 0.07f, 0.09f);
	}
	/* Lakitu: the lights, or the flag */
	if (ly < 60 && (lights || flagged)) {
		const float x = -0.55f * side, y = 0.40f - 0.012f * (float)(ly - 5) + (flagged ? 0.10f : 0.0f);
		lakitu(x, y, t);
		if (flagged) flag(x + 0.09f, y + 0.04f, t);
		else {
			const float lx = x + 0.17f;
			smk_line(x + 0.05f, y + 0.02f, lx, y + 0.27f, SMK_OTHERS);
			smk_line(lx, y + 0.27f, lx, y + 0.19f, SMK_OTHERS);
			box(lx - 0.035f, lx + 0.035f, y - 0.03f, y + 0.19f, SMK_OTHERS);
			for (int k = 0; k < 3; k++) {   /* two red ones, then the green one */
				const bool on = k == 2 ? green > 0 : k < red;
				const float cy = y + 0.155f - 0.072f * (float)k;
				smk_ellipse(lx, cy, 0.024f, 0.024f, 0xFF, on ? SMK_HERO : SMK_BACK);
				if (on) for (int r = 1; r < 4; r++) smk_ellipse(lx, cy, 0.006f * (float)r, 0.006f * (float)r, 0xFF, SMK_HERO);
			}
		}
	}
	if (round) {
		char s[12];
		snprintf(s, sizeof s, "ROUND %d", ram[0x152] % 5 + 1);
		text(s, 0.0f, 0.02f, 0.15f, SMK_HERO);
		FREE(-0.42f, 0.42f, -0.08f, 0.12f);
	}
	/* What is written: give up?, retry, the lap times, a time trial's choices */
	struct row r[8];
	const int n = learned ? race_rows(r, 8, p, vram) : 0;
	float y = 0.06f;
	const float top = y;
	int left = 256, lines = 0;
	bool laps = false, giveup = false, retry = false;
	for (int i = 0; i < n; i++) {
		if (r[i].x >= 176 && r[i].y >= 80) { r[i].n = 0; continue; }   /* lives and coins */
		laps |= r[i].x == 88 && r[i].y >= 37 && r[i].y <= 73 && strchr(r[i].s, '\'');
		giveup |= !strcmp(r[i].s, "YES");
		retry |= !strcmp(r[i].s, "RETRY");
	}
	giveup &= n <= 3;
	float wide_as = 0.0f;
	for (int i = 0; i < n; i++) {
		if (!r[i].n) continue;
		if (laps) {
			char s[44];
			if (r[i].y > 76) snprintf(s, sizeof s, "TOTAL %s", strlen(r[i].s) > 7 ? r[i].s + strlen(r[i].s) - 7 : r[i].s);
			else snprintf(s, sizeof s, "L%s", r[i].s);
			memcpy(r[i].s, s, sizeof r[i].s - 1);
			r[i].cursor = false;
		}
		const float w = scope_text_width(r[i].s, 0.08f);
		if (w > wide_as) wide_as = w;
		if (r[i].x + (r[i].cursor ? 8 : 0) < left) left = r[i].x;
		lines++;
	}
	if (lines) {
		const char *head = laps ? "LAP TIME" : giveup ? "GIVE UP?" : NULL;
		if (head) {
			text(head, 0.0f, y, 0.11f, SMK_HERO);
			wide_as = fmaxf(wide_as, 0.8f * scope_text_width(head, 0.11f));
			y -= 0.17f;
		}
		for (int i = 0; i < n; i++) {
			if (!r[i].n) continue;
			const int part = laps ? SMK_FIELD : r[i].cursor ? SMK_HERO : SMK_BACK;
			if (laps && r[i].y > 76) {
				smk_line(-0.5f * wide_as, y + 0.055f, 0.5f * wide_as, y + 0.055f, SMK_BACK);
				y -= 0.02f;
				text_r(r[i].s, 0.5f * wide_as, y, 0.08f, SMK_HERO);
			} else if (laps) text_r(r[i].s, 0.5f * wide_as, y, 0.08f, part);
			else text_l(r[i].s, -0.5f * wide_as, y, 0.08f, part);
			if (r[i].cursor) hero_mark(-0.5f * wide_as - 0.11f, y, 0.0034f, SMK_HERO);
			if (retry && lines < 4 && !strcmp(r[i].s, "RETRY")) for (int k = 1; k < ram[0x154] && k < 6; k++)   /* what is left of the tries */
				smk_kart_at(0.5f * wide_as + 0.05f + 0.16f * (float)k, y - 0.05f, 0.0045f, 0.5f * TAU, ram[0x1012] >> 1 & 7, SMK_OTHERS);
			y -= laps ? 0.115f : 0.13f;
		}
		FREE(-0.5f * wide_as - 0.2f, 0.5f * wide_as + (retry && lines < 4 ? 0.65f : 0.08f), y + 0.05f, top + 0.09f);
	}
	if (out_of_it) {
		text("RANKED OUT", 0.05f, lines ? y - 0.10f : -0.35f, 0.15f, SMK_HERO);
		const float at = lines ? y - 0.10f : -0.35f;
		FREE(-0.60f, 0.70f, at - 0.1f, at + 0.1f);
	}
	n_over = smk_end();
	smk_begin(over, OVER, 1.3f, 1.3f);   /* and the race stays away from it */
	for (int i = 0; i < frees; i++) smk_cover(free[i].x0, free[i].x1, free[i].y0, free[i].y1);
#undef FREE
}

int smk_over_end(struct smk_shape *out, int n, int max)
{
	for (int i = 0; i < n_over && n < max; i++) out[n++] = over[i];
	n_over = 0;
	return n;
}
