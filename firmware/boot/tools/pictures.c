/*
 * The loader's picture, drawn on the Mac: the code that draws lines and letters (../../common/scope, 20 KB) has no room
 * beside the loader, so it gets the finished shapes, as codes (src/show.c), and each letter by itself for the programs' names. Writes the header it is given.
 * Made for gain 1; show.c scales it to the tube or the scope.
 */
#include <stdio.h>

#include "loading.h"

static struct scope_dl dl;
static FILE *out;

static int part(int from)
{
	for (int i = from; i < dl.n; i++) {
		const struct scope_orbit *o = &dl.items[i];
		fprintf(out, "\t{%u, %u, %u, %u, %u, %u, %u, %u},\n", o->sx, o->sy, o->px, o->py, o->mux, o->mask, o->orbits, o->every);
	}
	return dl.n;
}
int main(int argc, char **argv)
{
	if (argc != 2 || !(out = fopen(argv[1], "w"))) return 1;
	/* as enum show (../src/show.h) */
	static const char *const texts[] = {"CONNECTING TO WIFI", "LOADING", "WAITING FOR THE SERVER", "LOOKING FOR THE STICK"};
	static const char font[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 !?.:'-";
	const float h = .16f, codes = 2047.5f;           /* the names' height (loading_name); a unit's codes */
	int end[8 + sizeof font], k = 0, n = 0;

	scope_dl_begin(&dl, 0, 0);
	fprintf(out, "/* made by tools/pictures.c */\nstatic const struct shape shapes[] = {\n");
	loading_frame(&dl);
	end[k++] = n = part(0);
	for (unsigned i = 0; i < sizeof texts / sizeof *texts; i++) { loading_text(&dl, texts[i]); end[k++] = n = part(n); }
	const int letters = k;
	for (const char *c = font; *c; c++) {
		dl.n = 0;                                /* the list hasn't room for all */
		scope_glyph(&dl, (uint32_t)*c, 0, -.1f - h / 2, h / 2);
		part(0);
		n += dl.n;
		end[k++] = n;
	}
	fprintf(out, "};\n/* where each part ends: the frame, the texts, the letters */\nstatic const uint16_t ends[] = {");
	for (int i = 0; i < k; i++) fprintf(out, "%d, ", end[i]);
	fprintf(out, "};\n#define LETTERS %d\nstatic const char font[] = \"%s\";\n/* from one to the next, codes */\n#define GAP %.2ff\nstatic const float wide[] = {", letters, font, .5f * h / 2 * codes);
	for (const char *c = font; *c; c++) fprintf(out, "%.2ff, ", (scope_font_width((uint32_t)*c) + .5f) * h / 2 * codes);
	const struct loading_moves *m = &loading_moves;
	fprintf(out, "};\nstatic const struct loading_moves moves = {%u, %u, %u, {%u, %u}, %u};\n", m->bar_size, m->bar_left, m->bar_mid, m->coin_size[0], m->coin_size[1], m->bar_orbits);
	return fclose(out) || dl.dropped;
}
