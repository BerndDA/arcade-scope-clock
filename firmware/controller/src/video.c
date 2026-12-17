/*
 * VIDEO over Wi-Fi, see video.h. The packets come in lwIP's callback (an interrupt on core 0);
 * the main loop starts and stops the video and shows the frames, under lwIP's lock.
 */
#include "video.h"

#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "c64.h"
#include "lwip/netif.h"
#include "lwip/udp.h"
#include "pad.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "settings.h"
#include "vfill.h"

#define HEAD      36
#define S_HEAD    22     /* shapes: the header, a shape, shapes per frame */
#define S_BYTES   10
#define S_MAX     512
#define SLOTS_MAX 10
#define QUIET_MS  8000   /* no packets that long: the stream has ended (Wi-Fi may drop out for a few seconds) */
#define CALL_MS   3000   /* a sender quiet that long that asks again calls the scene again */
#define AGAIN_MS  1000   /* after such a pause in the packets the clocks are compared anew */

enum use { FREE, FILLING, SHOWN };   /* SHOWN: handed to the output, free again when it's done with it */
struct slot {
	enum use use;
	uint32_t no, show;
	int got;                              /* orbits (or shapes) here so far */
	uint32_t have[S_MAX / 32];
	float bright;                         /* shapes */
	struct vframe f;
	uint8_t *bits;
};
static struct slot slots[SLOTS_MAX];
static int nslots;
static struct slot *last;      /* the last one shown: lost rings come from it */
_Static_assert(VF_ORBIT_MAX <= S_MAX, "have[]");

static struct udp_pcb *pcb;
static bool open, playing;     /* the scene is there and visible; the memory is ours */
static bool shapes, want_shapes;   /* what plays, or should: shapes instead of a picture */
static volatile bool wanted;   /* frames come, but it doesn't play yet (or the other kind) */
static volatile bool bye;
static volatile bool called;   /* a sender asked with the scene closed: open it (video_called) */
static ip_addr_t asker;        /* the last sender of any packet, and when */
static u16_t asker_port;
static uint32_t asker_ms;

static ip_addr_t peer;
static u16_t peer_port;
static bool first;             /* the next packet starts the clock comparison */
static uint32_t heard_ms;      /* the last packet */
static uint32_t shown_no;      /* frames up to this one are over */
static bool any_shown;
static int32_t delay;          /* ms, the sender's */
static int32_t offset;         /* our clock minus the sender's show time, for the fastest packets */
static uint32_t creep_ms, stat_ms;
static struct { uint32_t packets, bytes, shown, whole, lost, late, skipped, full; int32_t slack; } st;
static char stats[200];

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

static void reply(const ip_addr_t *to, u16_t port, const char *text)
{
	u16_t len = (u16_t)strlen(text);
	struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, len, PBUF_RAM);

	if (!p) return;
	memcpy(p->payload, text, len);
	udp_sendto(pcb, p, to, port);
	pbuf_free(p);
}

static struct slot *claim(struct slot *s)
{
	s->use = FILLING;
	s->got = 0;
	memset(s->have, 0, sizeof s->have);
	s->f.n = 0;
	return s;
}

static struct slot *slot_for(uint32_t no)
{
	struct slot *oldest = NULL;

	for (int i = 0; i < nslots; i++)
		if (slots[i].use == FILLING && slots[i].no == no) return &slots[i];
	for (int i = 0; i < nslots; i++) {
		struct slot *s = &slots[i];
		if (s->use == SHOWN && s != last && !beam_video_busy(&s->f)) s->use = FREE;
		if (s->use == FREE) return claim(s);
		if (s->use == FILLING && (!oldest || (int32_t)(s->no - oldest->no) < 0)) oldest = s;
	}
	if (!oldest || (int32_t)(no - oldest->no) < 0) return NULL;
	st.full++;
	return claim(oldest);
}

static void frame_packet(const struct pbuf *p, const ip_addr_t *addr, u16_t port, bool s_kind)
{
	uint32_t no, show, now = now_ms();
	uint16_t h[6];
	uint8_t head[HEAD];

	u16_t hb = s_kind ? S_HEAD : HEAD;

	if (pbuf_copy_partial(p, head, hb, 0) != hb) return;
	memcpy(&no, head + 4, 4);
	memcpy(&show, head + 8, 4);
	memcpy(h, head + 12, sizeof h);
	int n, steps = 0, from, count, rb, wait;
	if (s_kind) {
		n = h[0], from = h[1], count = h[2], wait = h[3];
		rb = S_BYTES;
		if (n < 1 || n > S_MAX) return;
	} else {
		n = h[0], steps = h[1], from = h[2], count = h[3], wait = h[5];
		rb = steps / 8;
		if (n < 1 || n > VF_ORBIT_MAX || (steps != VF_STEPS && steps != VF_STEPS / 2)) return;
	}
	if (count < 1 || from + count > n || p->tot_len != hb + count * rb) return;

	if (!playing || (s_kind != shapes && ip_addr_cmp(addr, &peer))) {   /* the main loop starts it; this frame is lost */
		want_shapes = s_kind;
		ip_addr_copy(peer, *addr);
		peer_port = port;
		wanted = true;
		return;
	}
	if (s_kind != shapes) return;
	bool same = ip_addr_cmp(addr, &peer) && port == peer_port;
	if (!same && now - heard_ms < AGAIN_MS) return;   /* one sender at a time */

	int32_t off = (int32_t)(now - show), d = wait && wait < VIDEO_DELAY_MS ? wait : VIDEO_DELAY_MS;
	if (first || !same || d != delay || now - heard_ms >= AGAIN_MS) {
		for (int i = 0; i < nslots; i++)
			if (slots[i].use == FILLING) slots[i].use = FREE;
		first = any_shown = false;
		offset = off;
		delay = d;
		creep_ms = now;
		ip_addr_copy(peer, *addr);
		peer_port = port;
	}
	heard_ms = now;
	if (off < offset) offset = off;
	st.packets++;
	st.bytes += p->tot_len;
	if (any_shown && (int32_t)(no - shown_no) <= 0) {
		st.late++;
		return;
	}
	int32_t slack = offset + delay - off;
	if (slack < st.slack) st.slack = slack;

	struct slot *s = slot_for(no);
	if (!s) return;
	if (!s->f.n) {
		s->no = no;
		s->show = show;
		s->f.n = n;
		s->f.steps = steps;
		if (s_kind) {
			s->bright = h[4] / 16.0f;
		} else {
			s->f.lines = h[4] == 1;
			memcpy(&s->f.a, head + 24, 4);
			memcpy(&s->f.b, head + 28, 4);
			memcpy(&s->f.c, head + 32, 4);
		}
	} else if (s->f.n != n || s->f.steps != steps) {
		return;
	}
	for (int i = from; i < from + count; i++) {
		if (s->have[i / 32] >> (i % 32) & 1) continue;   /* (a repeated packet) */
		s->have[i / 32] |= 1u << (i % 32);
		s->got++;
	}
	pbuf_copy_partial(p, s->bits + from * rb, (u16_t)(count * rb), hb);
}

static void on_udp(void *arg, struct udp_pcb *u, struct pbuf *p, const ip_addr_t *addr, u16_t port)
{
	(void)arg;
	(void)u;
	char m[4] = {0};

	pbuf_copy_partial(p, m, 4, 0);
	/* A sender that is new, or was quiet a while, and asks with the scene closed calls it. One
	 * that goes on sending (VICE asks all the time it runs) doesn't call it back when it's left */
	uint32_t now = now_ms();
	bool known = ip_addr_cmp(addr, &asker) && port == asker_port && now - asker_ms < CALL_MS;
	ip_addr_copy(asker, *addr);
	asker_port = port;
	asker_ms = now;
	if (!memcmp(m, "SVU?", 4) && !open && !known) called = true;
	if (!memcmp(m, "SVU1", 4)) {
		if (open) frame_packet(p, addr, port, false);
	} else if (!memcmp(m, "SVS1", 4)) {
		if (open) frame_packet(p, addr, port, true);
	} else if (!memcmp(m, "SVU?", 4)) {
		reply(addr, port, open ? "SVU! scope clock" : "SVU- scope clock");
	} else if (!memcmp(m, "SVU.", 4) && playing && ip_addr_cmp(addr, &peer) && port == peer_port) {
		bye = true;
	}
	pbuf_free(p);
}

void video_init(void)
{
	cyw43_arch_lwip_begin();
	pcb = udp_new();
	if (pcb && udp_bind(pcb, IP_ANY_TYPE, VIDEO_UDP_PORT) == ERR_OK) udp_recv(pcb, on_udp, NULL);
	cyw43_arch_lwip_end();
}

/* The memory: as many frames as fit into what the others lend */
static void lend(uint8_t *mem, size_t size)
{
	size_t each = shapes ? S_MAX * S_BYTES : VF_BYTES;

	for (; size >= each && nslots < SLOTS_MAX; mem += each, size -= each) {
		struct slot *s = &slots[nslots++];
		memset(s, 0, sizeof *s);
		s->bits = mem;
		s->f.bits = mem;
	}
}

static void start(void)
{
	pad_sleep(true);
	cyw43_arch_lwip_begin();
	shapes = want_shapes;
	cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   /* power saving holds packets back */
	cyw43_arch_lwip_end();

	nslots = 0;
	if (!shapes) {
		size_t size;
		uint8_t *mem = beam_video_start(&size);   /* from here on nobody draws a list */
		lend(mem, size);
	}
	lend(c64_reset(), 0x10000);   /* SID TUNES resets it again before it loads a tune */

	cyw43_arch_lwip_begin();
	last = NULL;
	first = true;
	bye = wanted = any_shown = false;
	memset(&st, 0, sizeof st);
	st.slack = INT32_MAX;
	heard_ms = stat_ms = now_ms();
	stats[0] = 0;
	playing = true;
	cyw43_arch_lwip_end();
	printf("video: %s from %s, %d frames of memory; the pad sleeps\n", shapes ? "shapes" : "pictures", ip4addr_ntoa(ip_2_ip4(&peer)), nslots);
}

/* again: start() follows, the pad sleeps on (its search takes the radio for seconds) */
static void stop(bool again)
{
	if (!playing) return;
	cyw43_arch_lwip_begin();
	playing = wanted = false;   /* no packet writes into the memory any more */
	cyw43_wifi_pm(&cyw43_state, CYW43_DEFAULT_PM);
	cyw43_arch_lwip_end();
	if (!shapes) beam_video_stop();
	if (again) return;
	pad_sleep(false);
	printf("video: stopped\n");
}

void video_enter(void)
{
	wanted = false;
	open = true;
}

void video_leave(void)
{
	open = false;
	stop(false);
}

bool video_playing(void) { return playing; }

bool video_called(void)
{
	bool c = called;

	called = false;
	return c;
}

bool video_update(bool visible)
{
	open = visible;
	if (!visible) {
		stop(false);
		return false;
	}
	if (!playing) {
		if (wanted) start();
		return false;
	}
	if (wanted) {   /* the other kind */
		stop(true);
		start();
		return false;
	}
	uint32_t now = now_ms();
	if (bye || now - heard_ms > QUIET_MS) {
		printf("video: %s\n", bye ? "the Mac ended it" : "no more data");
		stop(false);
		return true;
	}
	if (now - creep_ms >= 1000) {   /* the two clocks drift apart: follow slowly */
		creep_ms += 1000;
		offset++;
	}
	if (now - stat_ms >= 1000) {
		/* Nothing asked of the radio chip here (the signal strength), and the LED on it stays as it
		 * is (main.c): a command may wait half a second among so many packets, and they with it */
		cyw43_arch_lwip_begin();
		snprintf(stats, sizeof stats, "wifi: %lu packets, %lu KB/s, %lu frames shown, %lu whole, %lu %s lost, %lu packets late, %lu frames skipped, %lu pushed out, spare %ld ms",
		         (unsigned long)st.packets, (unsigned long)(st.bytes / (now - stat_ms)), (unsigned long)st.shown, (unsigned long)st.whole,
		         (unsigned long)st.lost, shapes ? "shapes" : "rings", (unsigned long)st.late, (unsigned long)st.skipped, (unsigned long)st.full, st.packets ? (long)st.slack : 0L);
		reply(&peer, peer_port, stats);
		memset(&st, 0, sizeof st);
		st.slack = INT32_MAX;
		stat_ms = now;
		cyw43_arch_lwip_end();
	}
	return false;
}

/* The newest frame whose time has come */
bool video_show(void)
{
	if (!playing) return false;
	bool draw = false;
	cyw43_arch_lwip_begin();
	uint32_t now = now_ms();
	struct slot *s = NULL;
	for (int i = 0; i < nslots; i++) {
		struct slot *t = &slots[i];
		if (t->use != FILLING || !t->f.n || (int32_t)(now - (t->show + (uint32_t)(offset + delay))) < 0) continue;
		struct slot *older = !s ? NULL : (int32_t)(t->no - s->no) < 0 ? t : s;
		if (older) {
			older->use = FREE;
			st.skipped++;
		}
		if (older != t) s = t;
	}
	if (s && shapes) {
		shown_no = s->no;
		any_shown = true;
		if (s->got < s->f.n) {
			st.lost += (uint32_t)(s->f.n - s->got);
			s->use = FREE;
		} else {
			st.whole++;
			st.shown++;
			s->use = SHOWN;
			last = s;
			draw = true;
		}
	} else if (s) {
		int rb = s->f.steps / 8;
		if (s->got < s->f.n) {
			bool fits = last && last->f.n == s->f.n && last->f.steps == s->f.steps && last->f.lines == s->f.lines;
			for (int i = 0; i < s->f.n; i++) {
				if (s->have[i / 32] >> (i % 32) & 1) continue;
				if (fits) memcpy(s->bits + i * rb, last->bits + i * rb, (size_t)rb);
				else memset(s->bits + i * rb, 0, (size_t)rb);
			}
			st.lost += (uint32_t)(s->f.n - s->got);
		} else {
			st.whole++;
		}
		s->use = SHOWN;
		last = s;   /* before the output gets it: slot_for leaves it alone */
		beam_video_show(&s->f);
		st.shown++;
		shown_no = s->no;
		any_shown = true;
	}
	cyw43_arch_lwip_end();
	return draw;
}

/* The last one shown stays as it is until the next video_show() (slot_for leaves it alone) */
void video_shapes_draw(struct scope_dl *dl)
{
	if (!playing || !shapes || !last) return;
	if (!(dl->round_r > 0.0f)) {   /* a scope: the round picture made to fit its +-1 */
		scope_dl_round(dl, SCOPE_TUBE_R);
		scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	}
	for (int i = 0; i < last->f.n; i++) {
		const uint8_t *b = last->bits + i * S_BYTES;
		int16_t v[4];
		float f[4];

		memcpy(v, b + 2, sizeof v);
		for (int k = 0; k < 4; k++) f[k] = v[k] / 8192.0f;
		dl->bright = !(b[0] & 0x80) ? last->bright : b[0] == 0x80 ? 1.0f : 2.0f;   /* the background: dim, as in giana.c */
		if (!(b[0] & 0x7f)) scope_line(dl, f[0], f[1], f[2], f[3]);
		else if (f[2] > 0.0f && f[3] > 0.0f) scope_ellipse(dl, f[0], f[1], f[2], f[3], b[1]);
	}
}

void video_draw(struct scope_dl *dl)
{
	bool up = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP;

	scope_text(dl, "VIDEO", 0.0f, 0.35f, 0.14f);
	if (!settings.ssid[0]) {
		scope_text(dl, "NO WI-FI: @WIFI", 0.0f, -0.05f, 0.06f);
	} else if (!up) {
		scope_text(dl, "CONNECTING TO WI-FI", 0.0f, -0.05f, 0.06f);
	} else {
		scope_text(dl, "WAITING FOR THE MAC", 0.0f, -0.05f, 0.06f);
		scope_text(dl, "MAKE ARD   MAKE ZDF", 0.0f, -0.28f, 0.045f);
		scope_text(dl, ip4addr_ntoa(netif_ip4_addr(&cyw43_state.netif[CYW43_ITF_STA])), 0.0f, -0.46f, 0.045f);
	}
}

const char *video_stats(void) { return stats; }
