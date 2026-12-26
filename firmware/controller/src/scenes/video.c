/*
 * VIDEO over Wi-Fi, see video.h. The packets come in lwIP's callback (an interrupt on core 0);
 * the main loop starts and stops the video and shows the frames, under lwIP's lock.
 */
#include "video.h"

#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "digi_play.h"
#include "lwip/netif.h"
#include "lwip/udp.h"
#include "mode.h"
#include "pad.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "c64.h"
#include "vfill.h"
#include "viewer.h"

#define HEAD      36
#define S_HEAD    22     /* shapes: the header, a shape, shapes per frame */
#define S_BYTES   10
#define S_MAX     1024   /* a frame of shapes: 10 KB, so 9 of them in the modes' shared RAM (lend) */
#define SLOTS_MAX 10
#define QUIET_MS  8000   /* no packets that long: the stream has ended (Wi-Fi may drop out for a few seconds) */
#define CALL_MS   3000   /* a sender quiet that long that asks again calls the scene again */
#define AGAIN_MS  1000   /* after such a pause in the packets the clocks are compared anew */
#define A_HEAD    20     /* sound: the header */
#define A_RING    0x4000 /* samples, a power of two: 370 ms at 44.1 kHz */
#define A_LEAD_LONG_US 40000 /* the others, as the radio: the main loop is held up for 25 to 40 ms now and then */
#define A_LEAD_US 12000  /* queued ahead for a sender with a short delay: longer than a frame's drawing */
#define A_JUMP_MS 60     /* the sound further off the picture than that: it jumps */
#define R_HEAD    20     /* SID writes: the header; how many wait here for the main loop, a power of two */
#define R_QUEUE   256
#define R_QUIET_MS 400   /* no packet of them that long: silence until one comes */

enum use { FREE, FILLING, SHOWN };   /* SHOWN: handed to the output, free again when it's done with it */
struct slot {
	enum use use;
	uint32_t no, show;
	int got;                              /* orbits (or shapes) here so far */
	uint32_t have[S_MAX / 32];
	float bright;                         /* shapes */
	bool wide;                            /* made for a scope's 10 x 8 cm, not for the round tube */
	struct vframe f;
	uint8_t *bits;
};
static struct slot slots[SLOTS_MAX] MODE_VAR(video);   /* touched only while it plays */
static int nslots;
static struct slot *last;      /* the last one shown: lost rings come from it */
_Static_assert(VF_ORBIT_MAX <= S_MAX, "have[]");

static struct udp_pcb *pcb;
static bool open, playing;     /* the scene is there and visible; packets go into the memory */
static bool ended;             /* the stream is over: video_over() */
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

/* The sound: samples by their number in the stream; anchor: a sample's number and when the sender
 * shows it. The ring's samples are cleared as they are read, so a lost packet is silence */
static uint8_t a_ring_mem[A_RING] MODE_VAR(video);   /* its own: the frames need all ten slots for 150 ms at 50 a second */
static uint8_t *a_ring;
static volatile bool a_heard;  /* sound came: the main loop starts it (digi_play) */
static bool a_on;              /* we play it */
static bool a_anchored, a_reading;
static uint32_t a_pos, a_show, a_hz;   /* the anchor, the stream's rate */
static uint32_t a_read;        /* the next sample to play */
static uint32_t a_next;        /* the sample after the last one that came: a packet may bring some again */
static struct { uint32_t packets, jumps, lost, late; int32_t off_us; } ast;
static struct { uint32_t n, us, max; } dst;   /* drawing the shapes (core 0) */

/* Writes to the SID instead: from the packets to the main loop, which gives them to the bus with their time */
static struct { uint32_t due; uint8_t reg, val; } r_queue[R_QUEUE] MODE_VAR(video);
static uint32_t r_head, r_tail;   /* free-running */
static bool r_any;             /* r_next is set: the number of the next write to come */
static uint32_t r_next, r_heard_ms;
static bool r_8580;            /* the chip they are made for */
static bool r_on, r_muted;     /* we have the SID; volume 0 as nothing comes. The main loop's, as: */
static uint32_t r_last;        /* the last one's time: they must not go backwards */
static uint8_t r_volume, r_freq[3][2];
static struct { uint32_t packets, writes, lost, late, full; } rst;
static struct { uint32_t packets, bytes, shown, whole, lost, late, skipped, full; int32_t slack; } st;
static uint32_t beam_late;     /* the beam's late refills until the last statistics */
static char stats[600];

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
		first = any_shown = r_any = false;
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
			s->bright = (h[4] & 0x7FFF) / 16.0f;
			s->wide = h[4] >> 15;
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

/* "SVA1": the sound, see video.h */
static void sound_packet(const struct pbuf *p, const ip_addr_t *addr, u16_t port)
{
	static uint8_t b[1500];
	uint8_t head[A_HEAD];
	uint32_t pos, show, hz;
	uint16_t count;

	if (!playing || !a_ring || !any_shown || !ip_addr_cmp(addr, &peer) || port != peer_port) return;
	if (pbuf_copy_partial(p, head, A_HEAD, 0) != A_HEAD) return;
	memcpy(&pos, head + 4, 4);
	memcpy(&show, head + 8, 4);
	memcpy(&count, head + 12, 2);
	memcpy(&hz, head + 16, 4);
	if (!count || count > sizeof b || hz < 8000 || hz > 48000 || p->tot_len != A_HEAD + count) return;
	if (!a_anchored) a_next = pos;
	if ((int32_t)(pos - a_next) > 0) ast.lost += pos - a_next;
	const uint32_t new = (int32_t)(a_next - pos) > 0 ? a_next : pos, end = pos + count;   /* the ones that came for the first time */
	if (a_reading && (int32_t)(a_read - new) > 0 && (int32_t)(end - new) > 0) ast.late += a_read - new < end - new ? a_read - new : end - new;
	if ((int32_t)(end - a_next) > 0) a_next = end;
	a_pos = pos;
	a_show = show;
	a_hz = hz;
	a_anchored = true;
	ast.packets++;
	pbuf_copy_partial(p, b, count, A_HEAD);
	for (uint32_t k = 0; k < count; k++) {   /* into the ring, where it is ahead of the reader */
		uint32_t at = pos + k;
		if (!a_reading || at - a_read < A_RING) a_ring[at & (A_RING - 1)] = b[k];
	}
	a_heard = true;
}

/* digi_play's source: the ring at the sample the picture's time asks for, by its rate. A little
 * faster or slower to follow it; further off, a jump */
static int __not_in_flash_func(sound_read)(float *buf, int max, uint32_t *hz)
{
	int n = 0;

	cyw43_arch_lwip_begin();
	if (!playing || !a_anchored) {
		cyw43_arch_lwip_end();
		*hz = 44100;
		return playing ? 0 : -1;
	}
	/* When the next sample plays, in the sender's time, and so which one it is */
	int32_t ahead_us = (int32_t)(digi_due_us() - time_us_32());
	float when = (float)(int32_t)(now_ms() - (uint32_t)(offset + delay) - a_show) + (float)ahead_us / 1000.0f;
	float want = (float)a_pos + when * (float)a_hz / 1000.0f;
	float off = (float)(int32_t)(a_read - (uint32_t)(int32_t)want) + ((float)(int32_t)want - want);   /* samples ahead */
	if (!a_reading || off > (float)a_hz * A_JUMP_MS / 1000.0f || off < -(float)a_hz * A_JUMP_MS / 1000.0f) {
		if (a_reading) ast.jumps++;
		a_read = (uint32_t)(int32_t)want;
		a_reading = true;
		off = 0.0f;
	}
	ast.off_us = (int32_t)(off * 1e6f / (float)a_hz);
	/* 10 ms off: 0.5 % slower or faster, at most 1 % */
	float k = -off / (float)a_hz * 0.5f;
	k = k > 0.01f ? 0.01f : k < -0.01f ? -0.01f : k;
	*hz = (uint32_t)((float)a_hz * (1.0f + k) + 0.5f);
	for (; n < max && n < 512; n++, a_read++) {
		uint8_t *s = &a_ring[a_read & (A_RING - 1)];
		buf[n] = ((float)*s - 128.0f) * (1.0f / 128.0f);
		*s = 128;
	}
	cyw43_arch_lwip_end();
	return n;
}

static void sound_stopped(void)
{
	sid_bus_core1(false);
	a_on = false;
}

/* "SVR1": writes to the SID, see video.h. A packet brings the last ones again: those are known by their number */
static void sid_packet(const struct pbuf *p, const ip_addr_t *addr, u16_t port)
{
	uint8_t head[R_HEAD], w[4];
	uint32_t no, show;
	uint16_t count;

	if (!playing || first || a_on || !ip_addr_cmp(addr, &peer) || port != peer_port) return;
	if (pbuf_copy_partial(p, head, R_HEAD, 0) != R_HEAD) return;
	memcpy(&no, head + 4, 4);
	memcpy(&show, head + 8, 4);
	memcpy(&count, head + 12, 2);
	if (p->tot_len != R_HEAD + 4 * count) return;
	r_8580 = head[14] != 0;
	r_heard_ms = now_ms();
	rst.packets++;
	const uint32_t base = (show + (uint32_t)(offset + delay)) * 1000u;
	if (r_any && (int32_t)(no - r_next) > 0) rst.lost += no - r_next;
	for (int k = 0; k < count; k++) {
		if (r_any && (int32_t)(no + (uint32_t)k - r_next) < 0) continue;
		if (r_tail - r_head >= R_QUEUE) {
			rst.full++;
			return;   /* the next packet has the rest */
		}
		pbuf_copy_partial(p, w, 4, (u16_t)(R_HEAD + 4 * k));
		r_any = true;
		r_next = no + (uint32_t)k + 1;
		if (w[2] > 0x18) continue;
		r_queue[r_tail % R_QUEUE].due = base + 10u * (uint32_t)(w[0] | w[1] << 8);
		r_queue[r_tail % R_QUEUE].reg = w[2];
		r_queue[r_tail % R_QUEUE].val = w[3];
		r_tail++;
	}
}

static void sid_write(uint32_t due, uint8_t reg, uint8_t val)
{
	if ((int32_t)(due - r_last) < 0) due = r_last;
	r_last = due;
	sid_bus_queue(due, reg, val);
	viewer_sid(due, reg, val, C64_OUT_CLOCK_HZ);
}

/* The stream's frequencies are for 1 MHz: scaled to our PHI2 (vice_link.c does it, too) */
static void sid_scaled(uint32_t due, uint8_t reg, uint8_t val)
{
	const int base = reg / 7 * 7;

	if (reg >= 21 || reg - base > 1) {
		sid_write(due, reg, val);
		return;
	}
	r_freq[reg / 7][reg - base] = val;
	uint32_t f = (uint32_t)(((uint64_t)(r_freq[reg / 7][0] | r_freq[reg / 7][1] << 8) * 1000000u + C64_OUT_CLOCK_HZ / 2) / C64_OUT_CLOCK_HZ);
	if (f > 0xFFFF) f = 0xFFFF;
	sid_write(due, (uint8_t)base, (uint8_t)f);
	sid_write(due, (uint8_t)(base + 1), (uint8_t)(f >> 8));
}

static void sid_hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

/* Often, in the main loop: the writes that came go to the bus, which waits for their time */
static void sid_poll(void)
{
	if (r_head == __atomic_load_n(&r_tail, __ATOMIC_ACQUIRE)) {
		if (r_on && !r_muted && (int32_t)(now_ms() - r_heard_ms) > R_QUIET_MS) {
			r_muted = true;
			sid_write(time_us_32(), 0x18, 0);
		}
		return;
	}
	if (a_on) digi_stop();   /* samples until now */
	a_heard = false;
	if (!r_on) {   /* the clock's own sounds give the SID away */
		r_on = true;
		r_muted = false;
		sound_pause();
		sid_hush();
		sid_bus_restart();
		sid_bus_model(settings.sid_auto ? r_8580 : settings.sid8580);
		r_last = time_us_32();
		r_volume = 0;
		memset(r_freq, 0, sizeof r_freq);
		printf("video: its sound on the SID\n");
	}
	if (r_muted) {
		r_muted = false;
		sid_write(time_us_32(), 0x18, r_volume);
	}
	cyw43_arch_lwip_begin();
	for (; r_head != r_tail; r_head++) {
		const uint32_t due = r_queue[r_head % R_QUEUE].due, now = time_us_32();
		const uint8_t reg = r_queue[r_head % R_QUEUE].reg, val = r_queue[r_head % R_QUEUE].val;
		const bool late = (int32_t)(due - now) < 0;

		if (late) rst.late++;
		if (reg == 0x18) r_volume = val;
		rst.writes++;
		sid_scaled(late ? now : due, reg, val);
	}
	cyw43_arch_lwip_end();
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
	} else if (!memcmp(m, "SVA1", 4)) {
		if (open) sound_packet(p, addr, port);
	} else if (!memcmp(m, "SVR1", 4)) {
		if (open) sid_packet(p, addr, port);
	} else if (!memcmp(m, "SVS1", 4)) {
		if (open) frame_packet(p, addr, port, true);
	} else if (!memcmp(m, "SVU?", 4)) {
		char text[40];   /* what it can do: SVR1; SVA1 with shapes, too; wide shapes, as it is a scope */
		snprintf(text, sizeof text, "SVU%c scope clock, sid, pcm%s", open ? '!' : '-', settings.round ? "" : ", wide");
		reply(addr, port, text);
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

/* The memory: as many frames as fit */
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
	size_t size;
	uint8_t *mem;
	if (!shapes) {
		mem = beam_video_start(&size);   /* the lists': from here on nobody draws one */
		lend(mem, size);
	}
	mem = mode_ram_rest(MODE_VIDEO, &size);
	lend(mem, size);
	a_ring = a_ring_mem;
	memset(a_ring, 128, A_RING);

	cyw43_arch_lwip_begin();
	last = NULL;
	first = true;
	bye = wanted = any_shown = false;
	a_heard = a_anchored = a_reading = false;
	r_any = false;
	r_head = r_tail = 0;
	memset(&ast, 0, sizeof ast);
	memset(&dst, 0, sizeof dst);
	memset(&rst, 0, sizeof rst);
	memset(&st, 0, sizeof st);
	st.slack = INT32_MAX;
	heard_ms = stat_ms = now_ms();
	struct beam_stats bs;
	beam_get_stats(&bs, 1);
	beam_late = bs.late;
	stats[0] = 0;
	playing = true;
	cyw43_arch_lwip_end();
	printf("video: %s from %s, %d frames of memory; the pad sleeps\n", shapes ? "shapes" : "pictures", ip4addr_ntoa(ip_2_ip4(&peer)), nslots);
}

/* again: start() follows, the pad sleeps on (its search takes the radio for seconds) */
static void stop(bool again)
{
	if (!playing) return;
	if (a_on && !again) digi_stop();   /* first: it reads the ring. Else it plays on: out of the DAC mode and in again takes half a second */
	cyw43_arch_lwip_begin();
	playing = wanted = false;   /* no packet writes into the memory any more */
	cyw43_wifi_pm(&cyw43_state, CYW43_DEFAULT_PM);
	cyw43_arch_lwip_end();
	if (!shapes) beam_video_stop();
	if (again) return;   /* (the SID stays the video's) */
	if (r_on) {
		r_on = false;
		sid_hush();
		sound_resume();
	}
	pad_sleep(false);
	printf("video: stopped\n");
}

static void enter(bool attract)
{
	(void)attract;
	wanted = ended = false;
	open = true;
}

static void leave(void)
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

bool video_over(void)
{
	bool e = ended;

	ended = false;
	return e;
}

/* Every 20 ms in the scene: starts and stops the video */
static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	(void)in;
	(void)pad;
	open = !paused;
	if (paused) {
		stop(false);
		return;
	}
	if (!playing) {
		if (wanted) start();
		return;
	}
	if (wanted) {   /* the other kind */
		stop(true);
		start();
		return;
	}
	uint32_t now = now_ms();
	/* Signed: a packet may have come since `now`, then heard_ms is later (unsigned, that ended the stream) */
	if (bye || (int32_t)(now - heard_ms) > QUIET_MS) {
		printf("video: %s\n", bye ? "the Mac ended it" : "no more data");
		stop(false);
		ended = true;
		return;
	}
	if (a_heard && !a_on) {   /* sound came: on the SID (the SIDKick's DAC), as the radio */
		struct digi_opts o;
		digi_opts_parse(&o, a_hz <= 22050 ? "22" : a_hz <= 33000 ? "32" : "");   /* as many writes as samples */
		o.lead_us = delay < 100 ? A_LEAD_US : A_LEAD_LONG_US;   /* a game: what comes late is still heard */
		sid_bus_restart();
		digi_play(sound_read, &o, sound_stopped);
		sid_bus_core1(true);   /* its writes, an interrupt each: a fifth of a core at 32 kHz */
		a_on = true;
		a_heard = r_on = false;
		printf("video: sound on %s at %lu Hz\n", digi_opts_name(&o), (unsigned long)o.rate);
	}
	if ((int32_t)(now - creep_ms) >= 1000) {   /* the two clocks drift apart: follow slowly */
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
		struct beam_stats bs;
		beam_get_stats(&bs, 1);
		size_t at = strlen(stats);
		snprintf(stats + at, sizeof stats - at, "; beam: %lu refills late, the slowest %lu us", (unsigned long)(bs.late - beam_late), (unsigned long)bs.fill_us);
		beam_late = bs.late;
		if (dst.n) {
			size_t len = strlen(stats);
			snprintf(stats + len, sizeof stats - len, "; drawing %lu us, %lu at most", (unsigned long)(dst.us / dst.n), (unsigned long)dst.max);
			memset(&dst, 0, sizeof dst);
		}
		if (ast.packets) {
			size_t len = strlen(stats);
			struct digi_stats ds;
			struct sid_bus_stats sb;
			digi_get_stats(&ds);
			sid_bus_get_stats(&sb, true);
			snprintf(stats + len, sizeof stats - len, "; sound: %lu packets, %lu samples lost, %lu late, %+ld us off the picture, %lu jumps, %lu gaps, filled every %lu us at most, %lu writes, latest %lu us late",
			         (unsigned long)ast.packets, (unsigned long)ast.lost, (unsigned long)ast.late, (long)ast.off_us, (unsigned long)ast.jumps,
			         (unsigned long)ds.gaps, (unsigned long)ds.apart_max, (unsigned long)sb.writes, (unsigned long)sb.late_max);
			ast.packets = ast.jumps = ast.lost = ast.late = 0;
		}
		if (rst.packets) {
			size_t len = strlen(stats);
			snprintf(stats + len, sizeof stats - len, "; SID: %lu writes, %lu lost, %lu late, %lu full", (unsigned long)rst.writes,
			         (unsigned long)rst.lost, (unsigned long)rst.late, (unsigned long)rst.full);
			memset(&rst, 0, sizeof rst);
		}
		reply(&peer, peer_port, stats);
		memset(&st, 0, sizeof st);
		st.slack = INT32_MAX;
		stat_ms = now;
		cyw43_arch_lwip_end();
	}
}

void video_edge(struct vframe *f)   /* as scope_edge_mark */
{
	f->edge = !settings_edge() ? VF_EDGE_NONE : settings.round ? VF_EDGE_ROUND : VF_EDGE_RECT;
	f->ex = SCOPE_EDGE_IN * (settings.round ? SCOPE_TUBE_R * SCOPE_TUBE_GAIN_X : SCOPE_SCREEN_X);
	f->ey = SCOPE_EDGE_IN * (settings.round ? SCOPE_TUBE_R * SCOPE_TUBE_GAIN_Y : SCOPE_SCREEN_Y);
}

/* The newest frame whose time has come */
bool video_show(void)
{
	if (!playing) return false;
	sid_poll();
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
		if (!settings.round) {   /* a scope: no higher than its screen, whatever the sender's --r */
			const float h = s->f.lines ? s->f.b + s->f.c : s->f.a * s->f.c;
			if (h > SCOPE_SCREEN_Y) {
				const float k = SCOPE_SCREEN_Y / h;
				s->f.a *= k;
				if (s->f.lines) { s->f.b *= k; s->f.c *= k; }
			}
		}
		video_edge(&s->f);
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
	const uint32_t t0 = time_us_32();
	if (!(dl->round_r > 0.0f)) {   /* a scope: the round picture made to fit its height; a wide one fills it */
		const float g = last->wide ? SCOPE_SIZE_FULL / SCOPE_TUBE_R : SCOPE_FIT_ROUND;
		if (!last->wide) scope_dl_round(dl, SCOPE_TUBE_R);
		scope_dl_gain(dl, g, g);
	}
	for (int i = 0; i < last->f.n; i++) {
		const uint8_t *b = last->bits + i * S_BYTES;
		int16_t v[4];
		float f[4];

		memcpy(v, b + 2, sizeof v);
		for (int k = 0; k < 4; k++) f[k] = v[k] / 8192.0f;
		dl->bright = !(b[0] & 0x80) ? last->bright : b[0] == 0x80 ? 1.0f : 2.0f;   /* the background: dim, as in giana.c */
		if (!(b[0] & 0x7f)) {
			const int k = dl->n;
			scope_line(dl, f[0], f[1], f[2], f[3]);
			if (b[0] & 0x80) scope_dl_window_short(dl, k);   /* a short one dim, too: lit for a part of its orbit */
		} else if (f[2] > 0.0f && f[3] > 0.0f) scope_ellipse(dl, f[0], f[1], f[2], f[3], b[1]);
	}
	const uint32_t us = time_us_32() - t0;
	dst.n++;
	dst.us += us;
	if (us > dst.max) dst.max = us;
}

static void draw(struct scope_dl *dl)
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

static const char *get_stats(void) { return playing ? stats : ""; }

const struct mode video_mode = {
	.parts = MODE_VIDEO,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.stats = get_stats,
};
