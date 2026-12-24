/*
 * BEAM RUNNER's levels, on the Mac (make check): does everything fit into
 * runner.c's arrays, can every level be played to its exit and every ring and
 * life be had, how much beam time does it take, how far does the attract mode
 * get. A search plays: it runs the game itself on many copies of its state,
 * four frames with each choice of keys at a time, and keeps the best.
 *
 *   build-host/runner_test                    all checks
 *   build-host/runner_test still L X FILE     level L (from 1) as an SVG, the runner X tiles in
 */
#include "../runner.c"

#include <stdlib.h>

#define DT 0.02f
#define STEP 4
#define BEAM 2500
#define MOST (BEAM * 6)

static struct scope_dl dl;
static int failed;

struct node { __typeof__(g) s; float score; uint32_t key; };
static struct node *now, *next;
static int order[MOST];

static int by_score(const void *a, const void *b)
{
	float x = next[*(const int *)a].score, y = next[*(const int *)b].score;
	return x < y ? 1 : x > y ? -1 : 0;
}

/* The rings and lives any copy has had */
static bool had[MAX_RINGS], had_heart[MAX_HEARTS];
static int most_orbits, most_shapes;

/* Plays level i; aim: < 0 to the exit, else to ring aim (hearts after the rings). Seconds, or -1 */
static float play(int i, int aim, int width)
{
	runner_reset(false);
	load(i);
	now[0].s = g;
	int n = 1;
	for (int t = 0; t < 120 * 50 / STEP; t++) {
		int m = 0;
		for (int k = 0; k < n; k++) {
			for (int a = 0; a < 6; a++) {
				g = now[k].s;
				struct scope_input in = { a / 2 == 1, a / 2 == 0, a % 2 };
				for (int f = 0; f < STEP && g.state == PLAY; f++) {
					runner_update(DT, in);
				}
				while (scope_sfx_take() >= 0) {}
				for (int r = 0; r < g.nring; r++) had[r] |= g.ring[r].got;
				for (int r = 0; r < g.nheart; r++) had_heart[r] |= g.heart[r].got;
				bool there = aim < 0 ? g.state == CLEAR : aim < MAX_RINGS ? had[aim] : had_heart[aim - MAX_RINGS];
				if (there) return (float)((t + 1) * STEP) * DT;
				if (g.state != PLAY) continue;
				float score = -fabsf(g.p.x - g.goal_x) + 4.0f * (float)-g.boss.hp;
				if (aim < 0 && g.boss.hp > 0 && g.boss.awake) score = 4.0f * (float)-g.boss.hp - 0.3f * fabsf(g.p.x - g.boss.x) - 1.0f;
				if (aim >= 0) {
					float x = aim < MAX_RINGS ? g.ring[aim].x : g.heart[aim - MAX_RINGS].x, y = aim < MAX_RINGS ? g.ring[aim].y : g.heart[aim - MAX_RINGS].y;
					score = -fabsf(g.p.x - x) - 0.3f * fabsf(g.p.y - y);
				}
				struct node *q = &next[m];
				q->s = g;
				q->score = score;
				q->key = (uint32_t)(g.p.x / 0.03f) * 2654435761u ^ (uint32_t)((g.p.y + 1.0f) / 0.03f) * 40503u ^
					 (uint32_t)((g.p.vx + 2.0f) / 0.3f) * 7919u ^ (uint32_t)((g.p.vy + 5.0f) / 0.3f) * 104729u ^ (uint32_t)g.boss.hp << 28;
				order[m] = m;
				m++;
			}
		}
		if (!m) return -1.0f;
		qsort(order, (size_t)m, sizeof order[0], by_score);
		static uint32_t seen[1 << 16];
		memset(seen, 0, sizeof seen);
		n = 0;
		for (int k = 0; k < m && n < width; k++) {
			const struct node *q = &next[order[k]];
			uint32_t h = q->key | 1u, at = (h * 2654435761u) >> 16;
			while (seen[at] && seen[at] != h) at = (at + 1) & 0xFFFF;
			if (seen[at] == h) continue;
			seen[at] = h;
			now[n++] = *q;
		}
		/* The best one's picture */
		g = now[0].s;
		scope_dl_begin(&dl, 0.0f, 0.0f);
		runner_draw(&dl);
		int o = scope_dl_orbits(&dl);
		most_orbits = o > most_orbits ? o : most_orbits;
		most_shapes = dl.n > most_shapes ? dl.n : most_shapes;
	}
	return -1.0f;
}

static int count(int i, const char *what)
{
	int n = 0;
	for (int r = 0; r < R; r++) {
		for (const char *c = runner_levels[i].map[r]; *c; c++) n += strchr(what, *c) != NULL;
	}
	return n;
}

static void need(int i, const char *what, int have, int want)
{
	if (have != want) {
		printf("level %d: %d of %d %s\n", i + 1, have, want, what);
		failed = 1;
	}
}

static void still(int li, float tiles, const char *file)
{
	runner_reset(false);
	load(li);
	while (g.level_t < 2.6f) runner_update(DT, (struct scope_input){ 0 });
	g.state = PLAY;
	g.p.x = tiles * TILE;
	g.p.y = 2.0f * TILE;
	g.cam = clamp_cam(g.p.x + 0.25f);
	g.boss.awake = true;
	scope_dl_begin(&dl, 0.0f, 0.0f);
	scope_dl_round(&dl, SCOPE_TUBE_R);
	scope_dl_gain(&dl, SCOPE_DG7_74A_GAIN_X, SCOPE_DG7_74A_GAIN_Y);
	runner_draw(&dl);
	FILE *f = fopen(file, "w");
	if (!f) exit(1);
	fprintf(f, "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-1.35 -1.35 2.7 2.7' width='900' height='900'>"
		   "<rect x='-2' y='-2' width='4' height='4' fill='#020604'/><circle r='1.3' fill='#04100a'/><g fill='none' stroke='#7dffb0' stroke-linecap='round'>\n");
	for (int i = 0; i < dl.n; i++) {
		const struct scope_orbit *o = &dl.items[i];
		float cx, cy, rx, ry;
		scope_orbit_shape(&dl, o, &cx, &cy, &rx, &ry);
		/* The beam time per length, against a long shape's */
		float b = (float)o->orbits * SCOPE_LREF / fmaxf(o->path_len, 0.02f) / (float)(o->every ? o->every : 1);
		fprintf(f, "<path stroke-width='%.4f' stroke-opacity='%.2f' d='", 0.007, (double)fminf(1.0f, 0.75f * powf(b, 0.6f)));
		for (int k = 0; k <= 32; k++) {
			float ph = (float)k * SCOPE_TAU / 32.0f, c = cosf(ph), s = sinf(ph);
			int m = SCOPE_MUX_SEL(o->mux);
			bool lit = m != SCOPE_MUX_COS || (o->mask >> ((k ? k - 1 : 0) / 4) & 1);
			float y = m == SCOPE_MUX_COS ? s : m == SCOPE_MUX_SIN ? -c : m == SCOPE_MUX_NSIN ? c : 0.0f;
			fprintf(f, "%c%.4f %.4f", k && lit ? 'L' : 'M', (double)(cx - rx * c), (double)-(cy + ry * y));
		}
		fprintf(f, "'/>\n");
	}
	fprintf(f, "</g></svg>\n");
	fclose(f);
	printf("%d shapes, %d orbits\n", dl.n, scope_dl_orbits(&dl));
}

int main(int argc, char **argv)
{
	if (argc == 5 && !strcmp(argv[1], "still")) {
		still(atoi(argv[2]) - 1, (float)atof(argv[3]), argv[4]);
		return 0;
	}
	now = malloc(BEAM * sizeof *now);
	next = malloc(MOST * sizeof *next);
	scope_srand(1);
	printf("state %zu bytes\n", sizeof g);
	int all_rings = 0;
	for (int i = 0; i < runner_level_count; i++) {
		runner_reset(false);
		load(i);
		need(i, "rings", g.nring, count(i, "o"));
		need(i, "enemies", g.nenemy, count(i, "EHWU"));
		need(i, "spikes", g.nspike, count(i, "^"));
		need(i, "springs", g.nspring, count(i, "S"));
		need(i, "checkpoints", g.ncheck, count(i, "C"));
		need(i, "crumbling tiles", g.ncrumb, count(i, "-"));
		need(i, "lifts", g.nlift, count(i, "MN"));
		need(i, "gates", g.ngate, count(i, "Z"));
		need(i, "lives", g.nheart, count(i, "L"));
		need(i, "starts and exits", g.has_goal + count(i, "P"), 2);
		for (int r = 0; r < R; r++) need(i, "columns", g.len[r], (int)strlen(g.map[r]));
		int edges = g.nedge, nring = g.nring, nheart = g.nheart;
		if (edges >= MAX_EDGES) need(i, "edges", edges, edges + 1);
		memset(had, 0, sizeof had);
		memset(had_heart, 0, sizeof had_heart);
		most_orbits = most_shapes = 0;
		float t = play(i, -1, BEAM);
		int orbits = most_orbits, shapes = most_shapes;
		if (t < 0.0f) failed = 1;
		int lost = 0;
		for (int k = 0; k < nring + nheart; k++) {
			bool ring = k < nring;
			if (ring ? had[k] : had_heart[k - nring]) continue;
			if (play(i, ring ? k : MAX_RINGS + k - nring, BEAM / 4) < 0.0f) {
				runner_reset(false);
				load(i);
				printf("level %d: out of reach: a %s at column %d\n", i + 1, ring ? "ring" : "life",
				       (int)((ring ? g.ring[k].x : g.heart[k - nring].x) / TILE));
				lost++;
			}
		}
		failed |= lost > 0;
		all_rings += nring;
		printf("%d %-15s %3d wide, %2d edges, %2d rings: %s in %.1f s; at most %d shapes, %d orbits%s\n", i + 1, runner_levels[i].name, g.W, edges, nring,
		       t < 0.0f ? "NO WAY to the exit" : "to the exit", (double)t, shapes, orbits, orbits > SCOPE_ORBITS_PER_FRAME ? " (over a frame)" : "");
		if (orbits > SCOPE_ORBITS_PER_FRAME) failed = 1;
	}
	printf("%d rings in all\n", all_rings);
	/* The attract mode, some minutes */
	runner_reset(true);
	int was = -1, tries = 0;
	for (int f = 0; f < 400 * 50; f++) {
		if (g.li != was) {
			printf("attract mode: level %d at %.0f s%s\n", g.li + 1, (double)((float)f * DT), tries >= 2 && was >= 0 ? " (gave up the last)" : "");
			tries = 0;
			was = g.li;
		}
		tries = g.tries;
		runner_update(DT, (struct scope_input){ 0 });
	}
	return failed;
}
