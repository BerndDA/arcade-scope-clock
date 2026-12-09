/*
 * Web radio, see radio.h.
 *
 * The network side runs in lwIP's callbacks (the CYW43 driver's background
 * context); the main loop takes the bytes and decodes. Between them a ring
 * of 64 KB: 2.5 s at 192 kbit/s, 4 s at 128. It is the C64 emulator's RAM,
 * idle while the radio plays: SID TUNES and the radio never run together
 * (entering SID TUNES stops the radio, and it loads its tune after a
 * c64_reset() of its own). Received bytes are acknowledged
 * to TCP only while the ring has room for a whole window more, so the
 * station sends no faster than the ring empties and nothing is dropped.
 *
 * Plain HTTP/1.0 (no chunks), redirects followed (the stations' short
 * addresses send on to their stream servers). Playback starts at 1 s of
 * stream in the ring; when it runs dry the SID is silent until 1 s is back.
 * After a lost connection it connects again (the short address) in 3 s.
 */
#include "radio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "c64.h"
#include "digi_play.h"
#include "lwip/dns.h"
#include "lwip/tcp.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "timesync.h"

#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#define RING_SIZE  0x10000   /* the C64's RAM; a power of two: the counters wrap cleanly */
#define PREBUF_S   1          /* seconds of stream before it plays */
#define RETRY_MS   3000
#define REDIRECTS  5
#define URL_MAX    512
#define STATUS_MS  10000

static const struct { const char *name, *url; } stations[] = {
	{"80s80s", "http://streams.80s80s.de/web/mp3-128/streams.80s80s.de/"},
	{"80s80s Party", "http://streams.80s80s.de/party/mp3-128/streams.80s80s.de/"},
	{"80s80s Depeche Mode", "http://streams.80s80s.de/dm/mp3-128/streams.80s80s.de/"},
	{"90s90s Hits", "http://streams.90s90s.de/pop/mp3-128/streams.90s90s.de/"},
	{"90s90s Eurodance", "http://streams.90s90s.de/eurodance/mp3-128/radiode/"},
	{"90s90s Techno", "http://streams.90s90s.de/techno/mp3-128/radiode/"},
};
#define NSTATIONS ((int)(sizeof stations / sizeof stations[0]))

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

static uint8_t *ring;   /* the C64 emulator's RAM, from c64_reset() */
static volatile uint32_t r_in, r_out;   /* bytes in, bytes out, counting on */
static uint32_t unacked;                /* received, not yet acknowledged to TCP */

/* ---- Decoding (main loop) */
static mp3dec_t dec;
static uint8_t in[4096];
static int in_len;
static int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
static float mono[1152];
static int m_n, m_at;
static uint32_t hz = 44100;
static int kbps;
static bool playing;    /* false while (re)buffering */
static float env = 0.1f;   /* the compressor's level */
static struct digi_opts opts;
static int station = -1;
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
		if (st == BODY && k < n) {
			uint32_t room = RING_SIZE - ring_used(), m = n - k;
			if (m > room) m = room;   /* can't happen with the window kept small enough */
			uint32_t at = r_in % RING_SIZE, first = RING_SIZE - at < m ? RING_SIZE - at : m;
			memcpy(ring + at, b + k, first);
			memcpy(ring, b + k + first, m - first);
			r_in += m;
		}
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
	                 "Icy-MetaData: 0\r\nConnection: close\r\n\r\n", path, host);
	st = HEADERS;
	hlen = 0;
	hfirst = true;
	http_code = 0;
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
			/* Mono, then a compressor: loud and even, as the few levels want it */
			for (int k = 0; k < n; k++) {
				float x = info.channels == 2 ? ((float)pcm[2 * k] + (float)pcm[2 * k + 1]) * (0.5f / 32768.0f)
				                             : (float)pcm[k] * (1.0f / 32768.0f);
				float a = x < 0.0f ? -x : x;
				env = a > env ? a : env * 0.99997f;   /* falls by half in about 0.5 s at 44.1 kHz */
				if (env < 0.05f) env = 0.05f;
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

static void list(void)
{
	for (int k = 0; k < NSTATIONS; k++) printf("  %d  %s%s\n", k + 1, stations[k].name, k == station ? "   (playing)" : "");
	printf("@radio N [16|22|32] [s0|s1|s2] [6581|8580], @radio http://..., @radio off\n");
	if (st != OFF) printf("radio: %s, %s\n", st_name[st], url);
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
		digi_stop();
		return;
	}
	char what[URL_MAX];
	const char *rest = strchr(args, ' ');
	size_t wl = rest ? (size_t)(rest - args) : strlen(args);
	if (wl >= sizeof what) wl = sizeof what - 1;
	memcpy(what, args, wl);
	what[wl] = 0;
	if (!digi_opts_parse(&opts, rest ? rest + 1 : "")) {
		list();
		return;
	}
	int n = atoi(what);
	const char *u = n >= 1 && n <= NSTATIONS ? stations[n - 1].url : what;
	if (strncmp(u, "http://", 7)) {
		list();
		return;
	}
	if (strcmp(timesync_state(), "CONNECTED")) {
		printf("radio: no Wi-Fi (%s; @wifi)\n", timesync_state());
		return;
	}

	digi_stop();   /* calls on_digi_stop if the radio played */
	station = n >= 1 && n <= NSTATIONS ? n - 1 : -1;
	ring = c64_reset();   /* borrowed: SID TUNES isn't on (main.c refuses @radio there) */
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
	cyw43_arch_lwip_begin();
	start();
	cyw43_arch_lwip_end();
	if (st == OFF) return;
	digi_play(radio_read, &opts, on_digi_stop);
	printf("radio: %s at %lu Hz, %s, noise shaping %d (@radio off stops)\n", station >= 0 ? stations[station].name : u,
	       (unsigned long)opts.rate, opts.chip->name, opts.order);
}

void radio_poll(void)
{
	if (st == OFF) return;
	uint32_t now = ms_now();

	if (st == RETRY && (int32_t)(now - retry_at) >= 0) {
		cyw43_arch_lwip_begin();
		if (st == RETRY) start();
		cyw43_arch_lwip_end();
	}
	if ((int32_t)(now - status_at) >= 0) {
		uint32_t span = STATUS_MS + now - status_at;
		float buf_s = kbps ? (float)ring_used() * 8.0f / ((float)kbps * 1000.0f) : 0.0f;
		printf("radio: %s, %d kbit/s %lu Hz, buffer %.1f s, decoding %lu %% of core 0 (%lu us a frame), %lu underruns\n",
		       st_name[st], kbps, (unsigned long)hz, (double)buf_s,
		       (unsigned long)(dec_us / 10u / span), (unsigned long)(dec_frames ? dec_us / dec_frames : 0),
		       (unsigned long)underruns);
		dec_us = dec_frames = underruns = 0;
		status_at = now + STATUS_MS;
	}
}
