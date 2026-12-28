/*
 * The loader's picture, drawn on the Mac: the code that draws lines and letters (../../common/scope, 20 KB) has no room
 * beside the loader, so it gets the finished shapes, as codes (src/show.c). Writes the header it is given.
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
	/* as ../../common/boot/programs.h counts them, and enum show (../src/show.h) */
	static const char *const names[] = {"CLOCK", "MARIO KART", "DOOM", "F-ZERO", "MARIO WORLD", "WOLFENSTEIN", "JACK IN THE DARK"}, *const texts[] = {"CONNECTING TO WIFI", "LOADING", "WAITING FOR THE SERVER"};
	int end[16], k = 0, n = 0;

	scope_dl_begin(&dl, 0, 0);
	fprintf(out, "/* made by tools/pictures.c */\nstatic const struct shape shapes[] = {\n");
	loading_frame(&dl);
	end[k++] = n = part(0);
	for (unsigned i = 0; i < sizeof names / sizeof *names; i++) { loading_name(&dl, names[i]); end[k++] = n = part(n); }
	for (unsigned i = 0; i < sizeof texts / sizeof *texts; i++) { loading_text(&dl, texts[i]); end[k++] = n = part(n); }
	fprintf(out, "};\n/* where each part ends: the frame, the names, the texts */\nstatic const uint16_t ends[] = {");
	for (int i = 0; i < k; i++) fprintf(out, "%d, ", end[i]);
	const struct loading_moves *m = &loading_moves;
	fprintf(out, "};\nstatic const struct loading_moves moves = {%u, %u, %u, {%u, %u}, %u};\n", m->bar_size, m->bar_left, m->bar_mid, m->coin_size[0], m->coin_size[1], m->bar_orbits);
	return fclose(out) || dl.dropped;
}
