/*
 * Frames over Wi-Fi, see wifi.h.
 */
#include "wifi.h"

#include <stdio.h>
#include <string.h>

#include "lwip/netif.h"
#include "lwip/udp.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "vbeam.h"

#define HEAD       36
#define SLOTS      10       /* 200 ms at 50 frames a second */
#define CONNECT_MS 20000
#define RETRY_MS   3000
#define QUIET_MS   1000     /* no packets that long: the next one starts a new stream */

struct slot {
	bool used;
	uint32_t no, show;
	int rings, steps, n;    /* n: rings here so far */
	bool lines;
	float a, b, c;
	uint32_t have[VB_MAX_RINGS / 32];
	uint8_t bits[VB_MAX_RINGS * VB_RING_BYTES];
};
static struct slot slots[SLOTS];

/* The last frame shown, for rings that get lost */
static uint8_t last[VB_MAX_RINGS * VB_RING_BYTES];
static int last_rings, last_steps;
static bool last_lines;

static const char *ssid, *pass;
static enum { OFF, CONNECTING, UP, WAIT } state = OFF;
static uint32_t state_ms;

static struct udp_pcb *pcb;
static ip_addr_t peer;
static u16_t peer_port;
static bool streaming;
static uint32_t heard_ms;      /* the last packet */
static uint32_t shown_no;      /* frames up to this one are over */
static bool any_shown;
static int32_t offset;         /* our clock minus the sender's show time, for the fastest packets */
static uint32_t creep_ms, stat_ms;
static struct { uint32_t packets, bytes, shown, whole, lost, late, skipped; int32_t slack; } st;

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

static void set_state(int s)
{
	state = s;
	state_ms = now_ms();
}

static void reply(const ip_addr_t *to, u16_t port, const char *text)
{
	u16_t len = (u16_t)strlen(text);
	struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, len, PBUF_RAM);

	if (!p) return;
	memcpy(p->payload, text, len);
	udp_sendto(pcb, p, to, port);
	pbuf_free(p);
}

static struct slot *slot_for(uint32_t no)
{
	struct slot *oldest = NULL;

	for (int i = 0; i < SLOTS; i++)
		if (slots[i].used && slots[i].no == no) return &slots[i];
	for (int i = 0; i < SLOTS; i++) {
		if (!slots[i].used) {
			memset(&slots[i], 0, offsetof(struct slot, bits));
			return &slots[i];
		}
		if (!oldest || (int32_t)(slots[i].no - oldest->no) < 0) oldest = &slots[i];
	}
	if ((int32_t)(no - oldest->no) < 0) return NULL;
	st.skipped++;
	memset(oldest, 0, offsetof(struct slot, bits));
	return oldest;
}

static void frame_packet(const struct pbuf *p, const ip_addr_t *addr, u16_t port)
{
	uint32_t no, show, now = now_ms();
	uint16_t h[6];
	uint8_t head[HEAD];

	if (pbuf_copy_partial(p, head, HEAD, 0) != HEAD) return;
	memcpy(&no, head + 4, 4);
	memcpy(&show, head + 8, 4);
	memcpy(h, head + 12, sizeof h);
	int rings = h[0], steps = h[1], first = h[2], count = h[3];
	if (rings < 1 || rings > VB_MAX_RINGS || (steps != VB_STEPS && steps != VB_STEPS / 2)) return;
	int rb = steps / 8;
	if (count < 1 || first + count > rings || p->tot_len != HEAD + count * rb) return;

	int32_t off = (int32_t)(now - show);
	if (!streaming || now - heard_ms > QUIET_MS || !ip_addr_cmp(addr, &peer) || port != peer_port) {   /* a new stream */
		for (int i = 0; i < SLOTS; i++) slots[i].used = false;
		streaming = true;
		any_shown = false;
		offset = off;
		creep_ms = stat_ms = now;
		memset(&st, 0, sizeof st);
		st.slack = INT32_MAX;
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
	int32_t slack = offset + WIFI_DELAY_MS - off;
	if (slack < st.slack) st.slack = slack;

	struct slot *s = slot_for(no);
	if (!s) return;
	if (!s->used) {
		s->used = true;
		s->no = no;
		s->show = show;
		s->rings = rings;
		s->steps = steps;
		s->lines = h[4] == 1;
		memcpy(&s->a, head + 24, 4);
		memcpy(&s->b, head + 28, 4);
		memcpy(&s->c, head + 32, 4);
	} else if (s->rings != rings || s->steps != steps) {
		return;
	}
	for (int i = first; i < first + count; i++) {
		if (s->have[i / 32] >> (i % 32) & 1) continue;   /* (a repeated packet) */
		s->have[i / 32] |= 1u << (i % 32);
		s->n++;
	}
	pbuf_copy_partial(p, s->bits + first * rb, (u16_t)(count * rb), HEAD);
}

static void on_udp(void *arg, struct udp_pcb *u, struct pbuf *p, const ip_addr_t *addr, u16_t port)
{
	(void)arg;
	(void)u;
	char m[4] = {0};

	pbuf_copy_partial(p, m, 4, 0);
	if (!memcmp(m, "SVU1", 4)) frame_packet(p, addr, port);
	else if (!memcmp(m, "SVU?", 4)) reply(addr, port, "SVU! scope-video");
	pbuf_free(p);
}

/* The newest frame whose time has come */
static void show(void)
{
	uint32_t now = now_ms();
	struct slot *s = NULL;

	for (int i = 0; i < SLOTS; i++) {
		struct slot *t = &slots[i];
		if (!t->used || (int32_t)(now - (t->show + (uint32_t)offset + WIFI_DELAY_MS)) < 0) continue;
		if (s && (int32_t)(t->no - s->no) < 0) {
			t->used = false;
			st.skipped++;
			continue;
		}
		if (s) {
			s->used = false;
			st.skipped++;
		}
		s = t;
	}
	if (!s) return;

	int rb = s->steps / 8;
	if (s->n < s->rings) {
		bool fits = last_rings == s->rings && last_steps == s->steps && last_lines == s->lines;
		for (int i = 0; i < s->rings; i++) {
			if (s->have[i / 32] >> (i % 32) & 1) continue;
			if (fits) memcpy(s->bits + i * rb, last + i * rb, (size_t)rb);
			else memset(s->bits + i * rb, 0, (size_t)rb);
		}
		st.lost += (uint32_t)(s->rings - s->n);
	} else {
		st.whole++;
	}
	struct vframe *f = vbeam_frame_begin();
	f->rings = s->rings;
	f->steps = s->steps;
	f->lines = s->lines;
	f->r = f->w = s->a;
	f->gx = f->h = s->b;
	f->gy = f->e = s->c;
	memcpy(f->bits, s->bits, (size_t)(s->rings * rb));
	memcpy(last, s->bits, (size_t)(s->rings * rb));
	last_rings = s->rings;
	last_steps = s->steps;
	last_lines = s->lines;
	vbeam_frame_publish(f);
	st.shown++;
	shown_no = s->no;
	any_shown = true;
	s->used = false;
}

static void connect(void)
{
	uint32_t auth = pass[0] ? CYW43_AUTH_WPA2_MIXED_PSK : CYW43_AUTH_OPEN;

	set_state(cyw43_arch_wifi_connect_async(ssid, pass[0] ? pass : NULL, auth) ? WAIT : CONNECTING);
}

void wifi_start(const char *name, const char *password)
{
	ssid = name;
	pass = password;
	if (!ssid[0] || cyw43_arch_init_with_country(CYW43_COUNTRY_WORLDWIDE)) return;
	cyw43_arch_enable_sta_mode();
	cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   /* no power saving: it holds packets back */
	pcb = udp_new();
	if (!pcb || udp_bind(pcb, IP_ANY_TYPE, WIFI_UDP_PORT) != ERR_OK) return;
	udp_recv(pcb, on_udp, NULL);
	connect();
}

void wifi_poll(void)
{
	if (state == OFF) return;
	cyw43_arch_poll();

	uint32_t now = now_ms(), age = now - state_ms;
	static uint32_t link_ms;
	if (now - link_ms >= 100) {
		link_ms = now;
		int link = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
		if (state == CONNECTING) {
			if (link == CYW43_LINK_UP) set_state(UP);
			else if (link < 0 || age > CONNECT_MS) set_state(WAIT);
		} else if (state == UP && link != CYW43_LINK_UP) {
			set_state(WAIT);
		} else if (state == WAIT && age > RETRY_MS) {
			cyw43_arch_disable_sta_mode();
			cyw43_arch_enable_sta_mode();
			cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
			connect();
		}
	}
	if (!streaming) return;
	show();

	if (now - creep_ms >= 1000) {   /* the two clocks drift apart: follow slowly */
		creep_ms += 1000;
		offset++;
	}
	if (now - stat_ms >= 1000) {
		char t[200];
		int32_t rssi = 0;
		cyw43_wifi_get_rssi(&cyw43_state, &rssi);
		snprintf(t, sizeof t, "wifi: %lu packets, %lu KB/s, %lu frames shown, %lu whole, %lu rings lost, %lu packets late, %lu frames skipped, spare %ld ms, %ld dBm",
		         (unsigned long)st.packets, (unsigned long)(st.bytes / (now - stat_ms)), (unsigned long)st.shown, (unsigned long)st.whole,
		         (unsigned long)st.lost, (unsigned long)st.late, (unsigned long)st.skipped, st.packets ? (long)st.slack : 0L, (long)rssi);
		reply(&peer, peer_port, t);
		memset(&st, 0, sizeof st);
		st.slack = INT32_MAX;
		stat_ms = now;
		if (now - heard_ms > QUIET_MS) streaming = false;
	}
}

const char *wifi_state(void)
{
	if (state == UP) return ip4addr_ntoa(netif_ip4_addr(netif_default));
	return state == OFF ? "off" : "connecting";
}
