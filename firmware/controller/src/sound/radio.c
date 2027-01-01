/*
 * Web radio, see radio.h.
 *
 * The network side runs in lwIP's callbacks (the CYW43 driver's background
 * context); the main loop takes the bytes and decodes. Between them a ring
 * of 64 KB: 2.5 s at 192 kbit/s, 4 s at 128. It is in the modes' shared RAM
 * (mode.h), idle while the radio plays: whatever else uses that stops the
 * radio first. Received bytes are acknowledged
 * to TCP only while the ring has room for a whole window more, so the
 * station sends no faster than the ring empties and nothing is dropped.
 *
 * Plain HTTP/1.0 (no chunks), redirects followed (the stations' short
 * addresses send on to their stream servers). Playback starts at 1 s of
 * stream in the ring; when it runs dry the SID is silent until 1 s is back.
 * After a lost connection it connects again (the short address) in 3 s.
 *
 * The song's title comes in the stream itself (ICY metadata): every
 * icy-metaint bytes of audio a length byte, then StreamTitle='...';. It is
 * taken out before the ring. Some stations send Latin-1: made UTF-8.
 *
 * The stations: stations.c.
 *
 * The WEB RADIO scene (radio_enter ... radio_draw) plays the station in the
 * settings, left/right change it, fire stops and plays; its picture is
 * common/scope/radio.c, from the samples just played.
 */
#include "radio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "dac_menu.h"
#include "digi_play.h"
#include "lwip/dns.h"
#include "lwip/tcp.h"
#include "mode.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "pad.h"
#include "files.h"
#include "roms.h"
#include "settings.h"
#include "sid_bus.h"
#include "stations.h"
#include "timesync.h"

#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_SCRATCH MODE_VAR(radio)   /* 16 KB, in the modes' shared RAM */
#include "minimp3.h"

#define RING_SIZE  0x10000   /* a power of two: the counters wrap cleanly */
#define PREBUF_S   1          /* seconds of stream before it plays */
#define RETRY_MS   3000
#define REDIRECTS  5
#define URL_MAX    512
#define STATUS_MS  10000
#define LEAD_US    40000      /* queued ahead: with a frame to decode and the menu to draw, a pass takes up to 28 ms */

#define NSTATIONS stations_count()

/* ---- State. The callbacks and the main loop share it: the main loop
 * touches it only inside cyw43_arch_lwip_begin/end, except the ring. */
enum st { OFF, DNS, CONNECT, HEADERS, BODY, RETRY };
static volatile enum st st = OFF;
static const char *st_name[] = {"off", "looking up", "connecting", "asking", "playing", "waiting to retry"};
static char start_url[URL_MAX], url[URL_MAX], host[128], path[URL_MAX];
static u16_t port;
static struct tcp_pcb *pcb;
static struct tcp_pcb *aborted;   /* drop() had to abort it: its callback must say so */
static int redirects;
static uint32_t retry_at;
static char hline[URL_MAX + 32];   /* a header line */
static int hlen, http_code;
static bool hfirst;
static char location[URL_MAX];
/* ICY metadata (lwIP context; the title read under the lwIP lock) */
static uint32_t meta_int, audio_left, meta_left;
static char meta[256];
static uint32_t meta_len;
static char title[128];
static volatile uint32_t title_seq;

static uint8_t ring[RING_SIZE] MODE_VAR(radio);   /* in the modes' shared RAM: only while it plays */
static volatile uint32_t r_in, r_out;   /* bytes in, bytes out, counting on */
static uint32_t unacked;                /* received, not yet acknowledged to TCP */

/* ---- Decoding (main loop). The big ones in the shared RAM, too */
static mp3dec_t dec MODE_VAR(radio);
static uint8_t in[4096] MODE_VAR(radio);
static int in_len;
static int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME] MODE_VAR(radio);
static float mono[1152] MODE_VAR(radio);
static int m_n, m_at;
static uint32_t hz = 44100;
static int kbps;
static bool playing;    /* false while (re)buffering */
static float env = 0.1f;   /* the compressor's level */
static struct digi_opts opts;
static int station = -1;   /* the list's, while it plays; -1 for an address or nothing */
/* The scene */
static bool in_scene, paused;
static char wanted[STATION_NAME];   /* the one of before the start, if the list hasn't got it: the server's is still to come */
static float vis[512] MODE_VAR(radio);   /* the samples just played, for the picture */
static uint32_t vis_at;
static uint32_t title_said;
/* Statistics since the last status line */
static uint32_t dec_us, dec_frames, underruns, status_at;

static uint32_t ms_now(void) { return to_ms_since_boot(get_absolute_time()); }
static uint32_t ring_used(void) { return r_in - r_out; }

/* ---- Network (lwIP context) */

static void ack_what_fits(void)
{
	if (pcb && unacked && RING_SIZE - ring_used() >= TCP_WND) {
		tcp_recved(pcb, (u16_t)unacked);
		unacked = 0;
	}
}

static void drop(void)
{
	if (!pcb) return;
	tcp_arg(pcb, NULL);
	tcp_recv(pcb, NULL);
	tcp_err(pcb, NULL);
	tcp_sent(pcb, NULL);
	if (tcp_close(pcb) != ERR_OK) {
		tcp_abort(pcb);
		aborted = pcb;
	}
	pcb = NULL;
	unacked = 0;
}

static void retry_later(const char *why)
{
	drop();
	if (st == OFF) return;
	printf("radio: %s, again in %d s\n", why, RETRY_MS / 1000);
	strcpy(url, start_url);
	redirects = 0;
	retry_at = ms_now() + RETRY_MS;
	st = RETRY;
}

static bool parse_url(const char *u)
{
	if (strncmp(u, "http://", 7)) return false;
	const char *h = u + 7, *p = strchr(h, '/'), *c = strchr(h, ':');
	size_t hl = p ? (size_t)(p - h) : strlen(h);

	port = 80;
	if (c && (!p || c < p)) {
		port = (u16_t)atoi(c + 1);
		hl = (size_t)(c - h);
	}
	if (!hl || hl >= sizeof host) return false;
	memcpy(host, h, hl);
	host[hl] = 0;
	snprintf(path, sizeof path, "%s", p ? p : "/");
	return true;
}

static void start(void);

/* One header line, without its CR LF */
static void header_line(void)
{
	hline[hlen] = 0;
	if (hfirst) {   /* "HTTP/1.1 302 Found" or "ICY 200 OK" */
		const char *sp = strchr(hline, ' ');
		http_code = sp ? atoi(sp + 1) : 0;
		hfirst = false;
		location[0] = 0;
	} else if (!strncasecmp(hline, "icy-metaint:", 12)) {
		meta_int = (uint32_t)atoi(hline + 12);
	} else if (!strncasecmp(hline, "location:", 9)) {
		const char *v = hline + 9;
		while (*v == ' ') v++;
		size_t n = strlen(v);
		if (n >= sizeof location) n = 0;   /* too long to be an address we can use */
		memcpy(location, v, n);
		location[n] = 0;
	}
}

/* The headers are over: play, follow a redirect, or give up */
static bool headers_done(void)
{
	if (http_code == 200) {
		st = BODY;
		audio_left = meta_int;
		meta_left = 0;
		return true;
	}
	if ((http_code == 301 || http_code == 302 || http_code == 303 || http_code == 307) && location[0]) {
		if (++redirects > REDIRECTS || !parse_url(location)) {
			retry_later("too many or odd redirects");
			return false;
		}
		snprintf(url, sizeof url, "%s", location);
		drop();
		start();
		return false;
	}
	char why[48];
	snprintf(why, sizeof why, "the station answered %d", http_code);
	retry_later(why);
	return false;
}

/* Audio into the ring */
static void put(const uint8_t *b, uint32_t m)
{
	uint32_t room = RING_SIZE - ring_used();
	if (m > room) m = room;   /* can't happen with the window kept small enough */
	uint32_t at = r_in % RING_SIZE, first = RING_SIZE - at < m ? RING_SIZE - at : m;
	memcpy(ring + at, b, first);
	memcpy(ring, b + first, m - first);
	r_in += m;
}

/* StreamTitle='...'; into title, as UTF-8 */
static void meta_done(void)
{
	meta[meta_len < sizeof meta ? meta_len : sizeof meta - 1] = 0;
	const char *t = strstr(meta, "StreamTitle='");
	if (!t) return;
	t += 13;
	const char *e = strstr(t, "';");
	size_t n = e ? (size_t)(e - t) : strlen(t);
	/* Valid UTF-8? Otherwise Latin-1 */
	bool utf8 = true;
	for (size_t i = 0; i < n && utf8; i++) {
		uint8_t c = (uint8_t)t[i];
		int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
		if (more < 0) utf8 = false;
		for (int j = 1; j <= more && utf8; j++) utf8 = i + (size_t)j < n && ((uint8_t)t[i + (size_t)j] & 0xC0) == 0x80;
		if (more > 0) i += (size_t)more;
	}
	size_t o = 0;
	for (size_t i = 0; i < n && o + 3 < sizeof title; i++) {
		uint8_t c = (uint8_t)t[i];
		if (utf8 || c < 0x80) {
			title[o++] = (char)c;
		} else {
			title[o++] = (char)(0xC0 | c >> 6);
			title[o++] = (char)(0x80 | (c & 0x3F));
		}
	}
	title[o] = 0;
	title_seq++;
}

/* Stream bytes: audio, with the metadata taken out */
static void body(const uint8_t *b, uint32_t n)
{
	while (n) {
		if (!meta_int) {
			put(b, n);
			return;
		}
		if (meta_left) {
			uint32_t m = meta_left < n ? meta_left : n;
			for (uint32_t i = 0; i < m; i++)
				if (meta_len < sizeof meta - 1) meta[meta_len++] = (char)b[i];
			meta_left -= m;
			b += m;
			n -= m;
			if (!meta_left) {
				meta_done();
				audio_left = meta_int;
			}
		} else if (!audio_left) {   /* the length byte */
			meta_left = 16u * *b++;
			n--;
			meta_len = 0;
			if (!meta_left) audio_left = meta_int;
		} else {
			uint32_t m = audio_left < n ? audio_left : n;
			put(b, m);
			audio_left -= m;
			b += m;
			n -= m;
		}
	}
}

static err_t recv_ret(struct tcp_pcb *tpcb) { return aborted == tpcb ? ERR_ABRT : ERR_OK; }

static err_t on_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
	(void)arg;
	(void)err;
	aborted = NULL;
	if (tpcb != pcb) {   /* an old connection */
		if (p) pbuf_free(p);
		return ERR_OK;
	}
	if (!p) {
		retry_later("the station closed the stream");
		return recv_ret(tpcb);
	}
	for (struct pbuf *q = p; q; q = q->next) {
		const uint8_t *b = q->payload;
		u16_t n = q->len, k = 0;
		while (st == HEADERS && k < n) {
			char c = (char)b[k++];
			if (c == '\n') {
				if (hlen == 0) {   /* the empty line */
					if (!headers_done()) {
						pbuf_free(p);
						return recv_ret(tpcb);
					}
				} else {
					header_line();
				}
				hlen = 0;
			} else if (c != '\r' && hlen < (int)sizeof hline - 1) {
				hline[hlen++] = c;
			}
		}
		if (st == BODY && k < n) body(b + k, (uint32_t)(n - k));
	}
	unacked += p->tot_len;
	pbuf_free(p);
	ack_what_fits();
	return ERR_OK;
}

static void on_err(void *arg, err_t err)
{
	(void)arg;
	pcb = NULL;   /* lwIP has freed it */
	char why[40];
	snprintf(why, sizeof why, "connection lost (%d)", err);
	retry_later(why);
}

static err_t on_connected(void *arg, struct tcp_pcb *tpcb, err_t err)
{
	(void)arg;
	aborted = NULL;
	if (err != ERR_OK) {
		retry_later("could not connect");
		return aborted == tpcb ? ERR_ABRT : ERR_OK;
	}
	char req[URL_MAX + 256];
	int n = snprintf(req, sizeof req,
	                 "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: ScopeClock/1.0\r\nAccept: */*\r\n"
	                 "Icy-MetaData: 1\r\nConnection: close\r\n\r\n", path, host);
	st = HEADERS;
	hlen = 0;
	hfirst = true;
	http_code = 0;
	meta_int = 0;
	tcp_write(tpcb, req, (u16_t)n, TCP_WRITE_FLAG_COPY);
	tcp_output(tpcb);
	return ERR_OK;
}

static void connect_to(const ip_addr_t *addr)
{
	pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
	if (!pcb) {
		retry_later("no memory for a connection");
		return;
	}
	tcp_recv(pcb, on_recv);
	tcp_err(pcb, on_err);
	st = CONNECT;
	if (tcp_connect(pcb, addr, port, on_connected) != ERR_OK) retry_later("could not connect");
}

static void on_dns(const char *name, const ip_addr_t *addr, void *arg)
{
	(void)name;
	(void)arg;
	if (st != DNS) return;
	if (!addr) retry_later("name not found");
	else connect_to(addr);
}

static void start(void)
{
	ip_addr_t addr;

	if (!parse_url(url)) {
		printf("radio: only http:// addresses: %s\n", url);
		st = OFF;
		return;
	}
	st = DNS;
	err_t e = dns_gethostbyname(host, &addr, on_dns, NULL);
	if (e == ERR_OK) connect_to(&addr);
	else if (e != ERR_INPROGRESS) retry_later("can't look up the name");
}

/* ---- Decoding (main loop) */

/* Ring bytes into the decoder's input buffer */
static void take_input(void)
{
	uint32_t want = sizeof in - (uint32_t)in_len, have = ring_used();
	uint32_t n = want < have ? want : have;
	for (uint32_t k = 0; k < n; k++) in[in_len + (int)k] = ring[(r_out + k) % RING_SIZE];
	in_len += (int)n;
	r_out += n;
	if (n) {
		cyw43_arch_lwip_begin();
		ack_what_fits();
		cyw43_arch_lwip_end();
	}
}

/* One frame into mono[]; false if there isn't enough stream */
static bool decode_frame(void)
{
	mp3dec_frame_info_t info;

	for (;;) {
		take_input();
		if (in_len < 1024 && ring_used() == 0) return false;
		uint32_t t = time_us_32();
		int n = mp3dec_decode_frame(&dec, in, in_len, pcm, &info);
		dec_us += time_us_32() - t;
		if (info.frame_bytes > 0) {
			memmove(in, in + info.frame_bytes, (size_t)(in_len - info.frame_bytes));
			in_len -= info.frame_bytes;
		}
		if (n > 0) {
			dec_frames++;
			hz = (uint32_t)info.hz;
			kbps = info.bitrate_kbps;
			/* Mono, then a compressor: loud and even, as the SID's few levels want it. The
			 * SIDKick's 8-bit DAC needs no more than 2x: more pumps and lifts the stream's
			 * own noise in quiet parts */
			const float lo = opts.dac ? 0.45f : 0.05f;
			for (int k = 0; k < n; k++) {
				float x = info.channels == 2 ? ((float)pcm[2 * k] + (float)pcm[2 * k + 1]) * (0.5f / 32768.0f)
				                             : (float)pcm[k] * (1.0f / 32768.0f);
				float a = x < 0.0f ? -x : x;
				env = a > env ? a : env * 0.99997f;   /* falls by half in about 0.5 s at 44.1 kHz */
				if (env < lo) env = lo;
				float y = x * (0.9f / env);
				mono[k] = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
			}
			m_n = n;
			m_at = 0;
			return true;
		}
		if (info.frame_bytes == 0) {   /* needs more stream */
			if (in_len >= (int)sizeof in) in_len = 0;   /* a full buffer without a frame: start over */
			if (ring_used() == 0) return false;
		}
	}
}

static int radio_read(float *buf, int max, uint32_t *out_hz)
{
	if (!playing) {
		if (st != BODY || ring_used() < (uint32_t)PREBUF_S * 16000u) return 0;   /* 1 s at 128 kbit/s */
		playing = true;
	}
	if (m_at >= m_n && !decode_frame()) {
		playing = false;
		underruns++;
		return 0;
	}
	int n = m_n - m_at < max ? m_n - m_at : max;
	memcpy(buf, mono + m_at, (size_t)n * sizeof *buf);
	for (int k = 0; k < n; k++) vis[vis_at++ % 512] = buf[k];
	m_at += n;
	*out_hz = hz;
	return n;
}

/* ---- Control (main loop) */

static void stop_net(void)
{
	cyw43_arch_lwip_begin();
	st = OFF;
	drop();
	cyw43_arch_lwip_end();
}

static void on_digi_stop(void)
{
	stop_net();
	station = -1;
	printf("radio: off\n");
}

#ifdef SID_KICK
#define DAC_OPT " [dac|fine|sid]"
#else
#define DAC_OPT ""
#endif

static void list(void)
{
	for (int k = 0; k < NSTATIONS; k++) printf("  %d  %s%s\n", k + 1, stations_name(k), k == station ? "   (playing)" : "");
	printf("@radio N [16|22|32|44] [s0|s1|s2] [6581|8580]" DAC_OPT ", @radio http://..., @radio off\n");
	if (st != OFF) printf("radio: %s, %s\n", st_name[st], url);
}

/* The digi options, here with 11 bits if the SIDKick can and nothing else is said */
static bool options(const char *args)
{
	if (!digi_opts_parse(&opts, args)) return false;
	char buf[48];
	snprintf(buf, sizeof buf, " %.45s ", args);
	if (opts.fine || !opts.dac || strstr(buf, " dac ") || !digi_fine()) return true;
	snprintf(buf, sizeof buf, "fine %.40s", args);
	return digi_opts_parse(&opts, buf);
}

/* In the scene the SIDKick stays ours from one station to the next: each change takes it half a second and more */
static bool held;
static void hold(bool on)
{
	on = on && opts.fine && digi_fine();
	if (on == held) return;
	held = on;
	sid_bus_snes(on);
}

/* Play an address (idx: its place in the list, or -1); false without Wi-Fi */
static bool play(int idx, const char *u)
{
	if (strcmp(timesync_state(), "CONNECTED")) return false;
	digi_stop();   /* calls on_digi_stop if the radio played */
	station = idx;
	mode_ram(MODE_RADIO);   /* no mode is on, nor SID TUNES (console.c refuses @radio there) */
	snprintf(start_url, sizeof start_url, "%s", u);
	snprintf(url, sizeof url, "%s", u);
	r_in = r_out = 0;
	in_len = m_n = m_at = 0;
	playing = false;
	env = 0.1f;
	mp3dec_init(&dec);
	dec_us = dec_frames = underruns = 0;
	status_at = ms_now() + STATUS_MS;
	redirects = 0;
	memset(vis, 0, sizeof vis);
	cyw43_arch_lwip_begin();
	title[0] = 0;
	title_said = ++title_seq;
	start();
	cyw43_arch_lwip_end();
	if (st == OFF) return true;
	opts.lead_us = LEAD_US;
	opts.dark = !dac_led_on(DAC_RADIO);
	hold(in_scene);
	digi_play(radio_read, &opts, on_digi_stop);
	printf("radio: %s at %lu Hz, %s, noise shaping %d\n", idx >= 0 ? stations_name(idx) : u,
	       (unsigned long)opts.rate, digi_opts_name(&opts), opts.order);
	return true;
}

void radio_command(const char *args)
{
	while (*args == ' ') args++;
	if (!*args) {
		list();
		return;
	}
	if (!strcmp(args, "off")) {
		if (st == OFF && !digi_playing()) printf("radio: off\n");
		if (in_scene) paused = true;   /* or the scene starts it again */
		digi_stop();
		return;
	}
	char what[URL_MAX];
	const char *rest = strchr(args, ' ');
	size_t wl = rest ? (size_t)(rest - args) : strlen(args);
	if (wl >= sizeof what) wl = sizeof what - 1;
	memcpy(what, args, wl);
	what[wl] = 0;
	if (!options(rest ? rest + 1 : "")) {
		list();
		return;
	}
	int n = atoi(what), idx = n >= 1 && n <= NSTATIONS ? n - 1 : -1;
	const char *u = idx >= 0 ? stations_url(idx) : what;
	if (strncmp(u, "http://", 7)) {
		list();
		return;
	}
	if (in_scene && idx >= 0) {
		settings.station = (uint8_t)idx;   /* main.c saves it */
		wanted[0] = 0;
	}
	paused = false;
	if (!play(idx, u)) printf("radio: no Wi-Fi (%s; @wifi)\n", timesync_state());
}

/* ---- The scene */

static int scene_station(void) { return settings.station < NSTATIONS ? settings.station : 0; }

const char *radio_station(void) { return wanted[0] ? wanted : stations_name(scene_station()); }

void radio_want(int n, const char *name)
{
	const int i = stations_find(name);

	wanted[0] = 0;
	if (i < 0) snprintf(wanted, sizeof wanted, "%s", name);
	settings.station = (uint8_t)(i >= 0 ? i : n);
}

/* It isn't in the list, but the server's may have it */
static bool list_to_come(void) { return wanted[0] && !held && files_any() && !roms_radio_asked(); }

void radio_stations(const char *m3u)
{
	char was[STATION_NAME];

	snprintf(was, sizeof was, "%s", radio_station());
	if (!stations_read(m3u)) return;
	const int i = stations_find(was);
	settings.station = (uint8_t)(i >= 0 ? i : 0);
	wanted[0] = 0;
	if (station < 0) return;
	station = stations_find_url(start_url);   /* it plays on, wherever it is now */
	if (in_scene && station != settings.station) digi_stop();   /* gone, or another address: radio_poll starts it anew */
}

void radio_enter(void)
{
	if (st == OFF) mode_ram(MODE_RADIO);   /* (else it plays already) */
	in_scene = true;
	paused = false;
	pad_picture_later(1000);   /* the card with a second of the scene */
	options("");   /* the defaults */
}

void radio_leave(void)
{
	in_scene = false;
	digi_stop();
	hold(false);
}

bool radio_update(struct scope_input in)
{
	static struct scope_input prev;
	int n = scene_station();
	bool changed = false;

	if (in.left && !prev.left) n = (n + NSTATIONS - 1) % NSTATIONS;
	if (in.right && !prev.right) n = (n + 1) % NSTATIONS;
	if (n != scene_station()) {
		settings.station = (uint8_t)n;
		wanted[0] = 0;
		changed = true;
		paused = false;
		pad_picture_later(1000);
		digi_stop();   /* radio_poll starts the new one */
	}
	if (in.fire && !prev.fire) {
		paused = !paused;
		if (paused) digi_stop();
	}
	prev = in;
	return changed;
}

void radio_draw(struct scope_dl *dl, float dt)
{
	static struct scope_radio r MODE_VAR(radio);
	int idx = station >= 0 ? station : scene_station();
	const char *w = timesync_state();

	memset(&r, 0, sizeof r);
	snprintf(r.station, sizeof r.station, "%.39s", st != OFF && station < 0 ? host : list_to_come() ? wanted : stations_name(idx));
	cyw43_arch_lwip_begin();
	snprintf(r.title, sizeof r.title, "%s", title);
	cyw43_arch_lwip_end();
	r.progress = -1.0f;
	r.index = idx + 1;
	r.count = NSTATIONS;
	if (paused) snprintf(r.state, sizeof r.state, "STOPPED: FIRE PLAYS");
	else if (strcmp(w, "CONNECTED")) snprintf(r.state, sizeof r.state, strcmp(w, "OFF") ? "WI-FI %s" : "NO WI-FI: @WIFI", w);
	else if (st == DNS || st == CONNECT || st == HEADERS || st == OFF) snprintf(r.state, sizeof r.state, "CONNECTING");
	else if (st == RETRY) snprintf(r.state, sizeof r.state, "LOST: TRYING AGAIN");
	else if (!playing) {
		snprintf(r.state, sizeof r.state, "BUFFERING");
		r.progress = (float)ring_used() / ((float)PREBUF_S * 16000.0f);
	}
	if (st == BODY && playing) {
		r.n = 512;
		for (int k = 0; k < 512; k++) r.wave[k] = vis[(vis_at + (uint32_t)k) % 512];
		r.rate = (float)hz;
	}
	scope_scene_radio(dl, &r, dt);
}

/* The pad's screen (pad.h): the station and what plays. Built every frame;
 * pad_card_send sends it only when it changed. */
static void card(void)
{
	int idx = station >= 0 ? station : scene_station();
	char t[sizeof title];

	cyw43_arch_lwip_begin();
	snprintf(t, sizeof t, "%s", title);
	cyw43_arch_lwip_end();
	pad_card_begin();
	pad_card_line('K', "WEB RADIO   %d of %d", idx + 1, NSTATIONS);
	pad_card_line('T', "%s", st != OFF && station < 0 ? host : list_to_come() ? wanted : stations_name(idx));
	if (paused) pad_card_line('S', "Stopped");
	else if (strcmp(timesync_state(), "CONNECTED")) pad_card_line('S', "No Wi-Fi yet (%s)", timesync_state());
	if (t[0] && !paused) pad_card_line('X', "%s", t);
	pad_card_line('H', "LEFT / RIGHT: the station   A: stop or play");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
}

void radio_poll(void)
{
	if (in_scene) card();
	if (held) hold(!paused);

	uint32_t now = ms_now();

	/* The scene plays its station whenever it can: at the start, after Wi-Fi came, after a change */
	if (in_scene && !paused && st == OFF && !digi_playing() && !list_to_come()) {
		int idx = scene_station();
		play(idx, stations_url(idx));
	}
	if (st == OFF) return;
	if (st == RETRY && (int32_t)(now - retry_at) >= 0) {
		cyw43_arch_lwip_begin();
		if (st == RETRY) start();
		cyw43_arch_lwip_end();
	}
	if (title_seq != title_said) {
		char t[sizeof title];
		cyw43_arch_lwip_begin();
		snprintf(t, sizeof t, "%s", title);
		title_said = title_seq;
		cyw43_arch_lwip_end();
		if (t[0]) printf("radio: now %s\n", t);
	}
	if ((int32_t)(now - status_at) >= 0) {
		uint32_t span = STATUS_MS + now - status_at;
		float buf_s = kbps ? (float)ring_used() * 8.0f / ((float)kbps * 1000.0f) : 0.0f;
		struct digi_stats ds;
		digi_get_stats(&ds);
		printf("radio: %s, %d kbit/s %lu Hz, buffer %.1f s, decoding %lu %% of core 0 (%lu us a frame), %lu underruns, %lu gaps (%lu ms), updates %lu ms apart at most\n",
		       st_name[st], kbps, (unsigned long)hz, (double)buf_s,
		       (unsigned long)(dec_us / 10u / span), (unsigned long)(dec_frames ? dec_us / dec_frames : 0),
		       (unsigned long)underruns, (unsigned long)ds.gaps, (unsigned long)(ds.gap_us / 1000u),
		       (unsigned long)(ds.apart_max / 1000u));
		dec_us = dec_frames = underruns = 0;
		status_at = now + STATUS_MS;
	}
}
