/* The stick filled from the server (fill.c as it is): both simulated, a network that breaks off, a stick that is pulled out, somebody
 * who leaves in the middle. At every moment each list on the stick names only files that are there and whole */
#include <stdint.h>
static void sleep_us(uint64_t us);
#include "../src/system/fill.c"

#include <stdlib.h>

#define CHECK(c, ...) do { if (!(c)) { printf("fill_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)

struct settings settings = {.server = "mac:8766"};
static uint64_t now_us = 1000;
uint64_t time_us_64(void) { return now_us; }
static void sleep_us(uint64_t us) { now_us += 20 * us; }
static uint32_t rnd(uint32_t n) { return (uint32_t)rand() % n; }

/* remote.c's two, which read lists */
bool remote_index(const char **p)
{
	if (strncmp(*p, "SCOPE1 ", 7)) return false;
	*p += strcspn(*p, "\n");
	*p += **p == '\n';
	return true;
}
bool remote_next(const char **p, struct remote_line *l)
{
	char *end;
	l->size = (uint32_t)strtoul(*p, &end, 10);
	if (end == *p || *end != ' ') return false;
	l->crc = (uint32_t)strtoul(end + 1, &end, 16);
	l->name = end + 1;
	l->len = (int)strcspn(l->name, "\n");
	*p = l->name + l->len;
	*p += **p == '\n';
	return true;
}

/* ---- Two places for files */
struct f { char name[48]; uint8_t *d; uint32_t n; };
struct place { struct f f[3000]; int n; };
static struct place server, usb;
static struct f *find(struct place *p, const char *name)
{
	for (int i = 0; i < p->n; i++) if (!strcmp(p->f[i].name, name)) return &p->f[i];
	return NULL;
}
static void drop_file(struct place *p, const char *name)
{
	struct f *const f = find(p, name);
	if (!f) return;
	free(f->d);
	*f = p->f[--p->n];
}
static void put(struct place *p, const char *name, const void *d, uint32_t n)
{
	drop_file(p, name);
	struct f *const f = &p->f[p->n++];
	CHECK(p->n < 3000, "too many files");
	snprintf(f->name, sizeof f->name, "%s", name);
	f->d = malloc(n + 1);
	memcpy(f->d, d, n);
	f->n = n;
}

/* ---- The network */
static enum fetch_state fs;
static struct f *from;
static uint8_t *dest;
static uint32_t room, got, used, breaks_at, trouble;
static bool round_;
static uint64_t net_at;
static void begin(const char *url, uint8_t *to, uint32_t n, bool r)
{
	CHECK(!strncmp(url, "http://mac:8766/", 16), "%s", url);
	from = find(&server, url + 16);
	dest = to; room = n; round_ = r;
	got = used = 0;
	net_at = now_us + 5000;
	breaks_at = from && rnd(100) < trouble ? rnd(from->n + 1) : UINT32_MAX;
	fs = FETCH_BUSY;
}
void fetch_start(const char *url, uint8_t *to, uint32_t max) { begin(url, to, max, false); }
void fetch_stream(const char *url, uint8_t *to, uint32_t n) { CHECK(n >= 16384, "a small ring"); begin(url, to, n, true); }
void fetch_used(uint32_t n) { used += n; CHECK(used <= got, "used before it came"); }
void fetch_stop(void) { fs = FETCH_IDLE; }
uint32_t fetch_got(void) { return got; }
uint32_t fetch_size(void) { return fs == FETCH_IDLE || !from || !got ? 0 : from->n; }
const char *fetch_error(void) { return from ? "the server hung up" : "the server answered 404"; }
enum fetch_state fetch_poll(void)
{
	while (fs == FETCH_BUSY && now_us >= net_at) {
		net_at += 4000;
		if (!from || got >= breaks_at) return fs = FETCH_FAILED;
		for (int k = 0; k < 1460 && got < from->n && (!round_ || got - used < room); k++, got++) {
			CHECK(round_ || got < room, "no room");
			dest[round_ ? got % room : got] = from->d[got];
		}
		if (got == from->n) fs = FETCH_DONE;
	}
	return fs;
}

/* ---- The stick, as the SIDKick does it */
static enum stick_state ss;
static uint64_t stick_at;
static struct f new;
static bool has_not, pulled, snes, old_firmware;
static uint32_t size;
static int parts;
static const uint8_t *kept;              /* what goes over must stay as it is until it is over */
static uint32_t kept_n, kept_crc;
static struct { uint8_t what; char name[97]; uint32_t at, n, size; } q;
bool stick_memory(uint8_t *at, uint32_t n) { (void)at; (void)n; return true; }
void stick_memory_whole(uint8_t *at) { CHECK(at, "no memory"); }
static void ask(const char *name) { CHECK(snes, "no session"); CHECK(ss != STICK_BUSY, "two at once"); has_not = false; ss = STICK_BUSY; stick_at = now_us + 500 + rnd(20000); CHECK(!strncmp(name, "scope-clock/", 12), "%s", name); snprintf(q.name, sizeof q.name, "%s", name + 12); }
void stick_get(const char *name, uint8_t *to, uint32_t max)
{
	ask(name);
	q.what = 0;
	struct f *const f = find(&usb, q.name);
	if (!f) { has_not = true; return; }
	CHECK(f->n <= max, "no room for %s", name);
	memcpy(to, f->d, f->n);
	size = f->n;
}
void stick_fill(uint8_t what, const char *name, uint32_t at_, const uint8_t *data, uint32_t n, uint32_t all)
{
	ask(name);
	CHECK(n && n <= SFILE_BYTES, "%u bytes", n);
	q.what = what; q.at = at_; q.n = n; q.size = all;
	kept = data; kept_n = n; kept_crc = crc32(data, n);
}
/* No list names what isn't there */
static void sound_lists(void)
{
	for (int i = 0; i < usb.n; i++) {
		const char *const dot = strchr(usb.f[i].name, '.');
		if (!dot || !strcmp(usb.f[i].name, "lists.txt")) continue;
		usb.f[i].d[usb.f[i].n] = 0;
		const char *p = (const char *)usb.f[i].d;
		struct remote_line l;
		if (remote_index(&p)) while (remote_next(&p, &l)) {
			char n[64];
			snprintf(n, sizeof n, "%.*s/%08x", (int)(dot - usb.f[i].name), usb.f[i].name, l.crc);
			const struct f *const f = find(&usb, n);
			CHECK(f && f->n == l.size && crc32(f->d, f->n) == l.crc, "%s is named and isn't there", n);
		}
	}
}
enum stick_state stick_poll(void)
{
	if (ss != STICK_BUSY || now_us < stick_at) return ss;
	if (pulled) return ss = STICK_FAILED;
	if (!q.what) return ss = has_not ? STICK_FAILED : STICK_DONE;
	CHECK(crc32(kept, kept_n) == kept_crc, "the bytes changed on their way");
	if (q.what == SFILE_PART) {
		if (!q.at) { new.n = 0; }
		CHECK(q.at == new.n, "a part at %u, %u are there", q.at, new.n);
		new.d = realloc(new.d, new.n + q.n);
		memcpy(new.d + new.n, kept, q.n);
		new.n += q.n;
		parts++;
	} else if (q.what == SFILE_WHOLE) {
		if (new.n != q.size || crc32(new.d, new.n) != sfile_get(kept)) return ss = STICK_FAILED;
		put(&usb, q.name, new.d, new.n);
		new.n = 0;
	} else drop_file(&usb, q.name);
	if (q.what != SFILE_PART) sound_lists();
	return ss = STICK_DONE;
}
void stick_stop(void) { ss = STICK_IDLE; }
uint32_t stick_size(void) { return size; }
const char *stick_error(void) { return pulled ? "the stick stopped" : has_not ? "not on the stick" : "the stick doesn't take it (full, or locked?)"; }
bool stick_has_not(void) { return has_not; }

static uint64_t up;
bool sid_bus_wired(void) { return true; }
void sid_bus_snes(bool on) { snes = on; up = now_us + 700000; }
bool sid_bus_up(void) { return now_us > up; }
bool sid_bus_back(struct sback *b) { *b = (struct sback){.fills = !old_firmware}; return snes && now_us > up + 20000; }
void sound_pause(void) {}
void sound_resume(void) {}
void keep_again(void) {}

/* ---- What the server has */
static void serve(void)
{
	static const char *const kinds[] = {"acts", "games", "tunesaa", "tunes"};
	static char text[LIST_ROOM], lists_[2000];
	static uint8_t d[200000];
	int all = snprintf(lists_, sizeof lists_, "SCOPE1 5\n");

	for (int k = 0; k < 4; k++) {
		char name[48], txt[16];
		int n = 7;
		struct f *const was = find(&server, (snprintf(txt, sizeof txt, "%s.txt", kinds[k]), txt));
		strcpy(text, "SCOPE1 \n");
		n = 8;
		if (was) {                      /* most stay, some go */
			const char *p = (was->d[was->n] = 0, (const char *)was->d);
			struct remote_line l;
			remote_index(&p);
			while (remote_next(&p, &l)) {
				snprintf(name, sizeof name, "%s/%08x", kinds[k], l.crc);
				if (!rnd(10)) drop_file(&server, name);
				else n += snprintf(text + n, sizeof text - (size_t)n, "%u %08x %.*s\n", l.size, l.crc, l.len, l.name);
			}
		}
		for (uint32_t i = rnd(was ? 4 : 20); i; i--) {
			const uint32_t s = !rnd(8) ? 1 + rnd(sizeof d) : 1 + rnd(9000);
			for (uint32_t j = 0; j < s; j++) d[j] = (uint8_t)rand();
			snprintf(name, sizeof name, "%s/%08x", kinds[k], crc32(d, s));
			put(&server, name, d, s);
			n += snprintf(text + n, sizeof text - (size_t)n, "%u %08x File %u\n", s, crc32(d, s), i);
		}
		put(&server, txt, text, (uint32_t)n);
		all += snprintf(lists_ + all, sizeof lists_ - (size_t)all, "%d %08x %s\n", n, crc32(text, (uint32_t)n), kinds[k]);
	}
	const int n = snprintf(text, sizeof text, "#EXTM3U\n#EXTINF:-1,STATION %u\nhttp://x/\n", rnd(5));
	put(&server, "radio.txt", text, (uint32_t)n);
	all += snprintf(lists_ + all, sizeof lists_ - (size_t)all, "%d %08x radio\n", n, crc32(text, (uint32_t)n));
	put(&server, "lists.txt", lists_, (uint32_t)all);
}

static uint64_t mem[FILL_ROOM / 8];
static enum fill_phase run(int frames)
{
	while (frames-- && fill_look()->phase < FILL_DONE) { fill_poll(); now_us += 8000; }
	const enum fill_phase p = fill_look()->phase;
	if (p >= FILL_DONE) {
		CHECK(fill_busy(), "over at once");
		now_us += SHOW_US;
		CHECK(!fill_busy(), "it stays");
	}
	fill_stop();
	CHECK(!snes && ss != STICK_BUSY && fs != FETCH_BUSY, "something is left");
	return p;
}
static int left;
static void same(void)
{
	int n = 0;
	for (int i = 0; i < usb.n; i++) {
		if (!strncmp(usb.f[i].name, "state/", 6)) { n++; continue; }
		const struct f *const f = find(&server, usb.f[i].name);
		if (!f && strchr(usb.f[i].name, '/')) { n++; left++; continue; }   /* no list names it: it came, its list didn't, and the server has others by now */
		CHECK(f && f->n == usb.f[i].n && !memcmp(f->d, usb.f[i].d, f->n), "%s on the stick, not as on the server", usb.f[i].name);
	}
	CHECK(usb.n - n == server.n, "%d files, %d on the server", usb.n, server.n);
}

int main(void)
{
	int ends[6] = {0};

	srand(3);
	put(&usb, "state/clock", "scene", 5);
	serve();
	CHECK(fill_start((uint8_t *)mem, sizeof mem) && run(100000) == FILL_DONE, "%s", v.error);
	same();
	const int was = parts;
	CHECK(fill_start((uint8_t *)mem, sizeof mem) && run(100000) == FILL_DONE && parts == was, "nothing was new");
	/* as make stick leaves it, without lists.txt: looked at, nothing sent but that */
	drop_file(&usb, "lists.txt");
	CHECK(fill_start((uint8_t *)mem, sizeof mem) && run(100000) == FILL_DONE && parts == was + 1, "%d parts", parts - was);
	same();
	CHECK(!left, "files nobody names");
	for (int i = 0; i < 400; i++) {
		if (!rnd(3)) serve();
		trouble = rnd(3) ? 0 : 20;
		pulled = false;
		CHECK(fill_start((uint8_t *)mem, sizeof mem), "no start");
		if (!rnd(3)) for (uint32_t k = rnd(60); k; k--) { fill_poll(); now_us += 8000; }
		if (!rnd(6)) pulled = true;
		const enum fill_phase p = run(rnd(4) ? 100000 : (int)rnd(60));
		ends[p]++;
		sound_lists();
		if (p == FILL_DONE) same();
		CHECK(pulled || trouble || p != FILL_FAILED, "failed: %s", v.error);
		/* lost in the end, whatever it was: whole with a good network */
		if (rnd(5)) continue;
		pulled = false;
		trouble = 0;
		CHECK(fill_start((uint8_t *)mem, sizeof mem) && run(100000) == FILL_DONE, "%s", v.error);
		same();
	}
	old_firmware = true;
	CHECK(fill_start((uint8_t *)mem, sizeof mem) && run(1000) == FILL_FAILED, "an old firmware");
	settings.server[0] = 0;
	CHECK(!fill_start((uint8_t *)mem, sizeof mem), "without a server");
	printf("fill_test: ok (400 times: %d done, %d failed, %d left in the middle; %d parts)\n", ends[FILL_DONE], ends[FILL_FAILED], 400 - ends[FILL_DONE] - ends[FILL_FAILED], parts);
	return 0;
}
