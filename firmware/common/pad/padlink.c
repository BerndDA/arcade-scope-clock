/* See padlink.h */
#include "padlink.h"

#include <string.h>

#include "pad_key.h"        /* build/pad, by key.py: PAD_KEY, 32 bytes */

static const uint8_t key[32] = PAD_KEY;

/* ---- SHA-256 (FIPS 180-4), for messages of a few hundred bytes */
struct sha { uint32_t h[8]; uint8_t b[64]; uint32_t n; };

static uint32_t ror(uint32_t x, int k) { return x >> k | x << (32 - k); }
static void block(struct sha *s)
{
	static const uint32_t K[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
	uint32_t w[64], v[8];

	for (int i = 0; i < 16; i++) w[i] = (uint32_t)s->b[4 * i] << 24 | (uint32_t)s->b[4 * i + 1] << 16 | (uint32_t)s->b[4 * i + 2] << 8 | s->b[4 * i + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
	memcpy(v, s->h, sizeof v);
	for (int i = 0; i < 64; i++) {
		const uint32_t a = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
		const uint32_t b = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
		memmove(v + 1, v, 7 * sizeof v[0]);
		v[4] += a;
		v[0] = a + b;
	}
	for (int i = 0; i < 8; i++) s->h[i] += v[i];
}
static void sha_begin(struct sha *s)
{
	static const uint32_t H[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	memcpy(s->h, H, sizeof H);
	s->n = 0;
}
static void sha_add(struct sha *s, const void *p, size_t n)
{
	for (const uint8_t *b = p; n--; b++) {
		s->b[s->n++ % 64] = *b;
		if (s->n % 64 == 0) block(s);
	}
}
static void sha_end(struct sha *s, uint8_t out[32])
{
	const uint32_t bits = s->n * 8;
	const uint8_t one = 0x80, no = 0, len[8] = {0, 0, 0, 0, (uint8_t)(bits >> 24), (uint8_t)(bits >> 16), (uint8_t)(bits >> 8), (uint8_t)bits};

	sha_add(s, &one, 1);
	while (s->n % 64 != 56) sha_add(s, &no, 1);
	sha_add(s, len, 8);
	for (int i = 0; i < 32; i++) out[i] = (uint8_t)(s->h[i / 4] >> (24 - i % 4 * 8));
}

static void hmac2(char what, const void *text, size_t n, uint8_t out[32])     /* what: which use of the key, 0: none said */
{
	struct sha s;
	uint8_t pad[64];

	for (int i = 0; i < 64; i++) pad[i] = (uint8_t)((i < 32 ? key[i] : 0) ^ 0x36);
	sha_begin(&s);
	sha_add(&s, pad, 64);
	if (what) sha_add(&s, &what, 1);
	sha_add(&s, text, n);
	sha_end(&s, out);
	for (int i = 0; i < 64; i++) pad[i] ^= 0x36 ^ 0x5C;
	sha_begin(&s);
	sha_add(&s, pad, 64);
	sha_add(&s, out, 32);
	sha_end(&s, out);
}
void padlink_hmac(const void *text, size_t n, uint8_t out[32]) { hmac2(0, text, n, out); }

static bool same(const uint8_t *a, const uint8_t *b, size_t n)
{
	uint8_t d = 0;
	while (n--) d |= *a++ ^ *b++;
	return !d;
}

#define LOGIN (PADLINK_SSID + PADLINK_PASS)
static void cipher(uint8_t *d, const uint8_t nonce[PADLINK_NONCE])
{
	uint8_t from[PADLINK_NONCE + 1], k[32];

	memcpy(from, nonce, PADLINK_NONCE);
	for (int i = 0; i < LOGIN; i++) {
		from[PADLINK_NONCE] = (uint8_t)(i / 32);
		if (i % 32 == 0) hmac2('e', from, sizeof from, k);
		d[i] ^= k[i % 32];
	}
}

void padlink_ask(uint8_t msg[PADLINK_ASK], const uint8_t nonce[PADLINK_NONCE], const char *ssid, const char *pass)
{
	uint8_t tag[32], *d = msg + 1 + PADLINK_NONCE;

	memset(msg, 0, PADLINK_ASK);
	msg[0] = 'W';
	memcpy(msg + 1, nonce, PADLINK_NONCE);
	strncpy((char *)d, ssid, PADLINK_SSID - 1);
	strncpy((char *)d + PADLINK_SSID, pass, PADLINK_PASS - 1);
	cipher(d, nonce);
	hmac2('a', msg, PADLINK_ASK - PADLINK_TAG, tag);
	memcpy(d + LOGIN, tag, PADLINK_TAG);
}
bool padlink_asked(const uint8_t *msg, size_t n, uint8_t nonce[PADLINK_NONCE], char ssid[PADLINK_SSID], char pass[PADLINK_PASS])
{
	uint8_t tag[32], d[LOGIN];

	if (n != PADLINK_ASK || msg[0] != 'W') return false;
	hmac2('a', msg, PADLINK_ASK - PADLINK_TAG, tag);
	if (!same(tag, msg + PADLINK_ASK - PADLINK_TAG, PADLINK_TAG)) return false;
	memcpy(nonce, msg + 1, PADLINK_NONCE);
	memcpy(d, msg + 1 + PADLINK_NONCE, LOGIN);
	cipher(d, nonce);
	memcpy(ssid, d, PADLINK_SSID);
	memcpy(pass, d + PADLINK_SSID, PADLINK_PASS);
	ssid[PADLINK_SSID - 1] = pass[PADLINK_PASS - 1] = 0;
	memset(d, 0, sizeof d);
	return true;
}

void padlink_say(uint8_t msg[PADLINK_SAY], const uint8_t nonce[PADLINK_NONCE], enum padlink_state s, const uint8_t ip[4], uint16_t port)
{
	uint8_t tag[32], *d = msg + PADLINK_NONCE;

	memcpy(msg, nonce, PADLINK_NONCE);
	d[0] = (uint8_t)s;
	memcpy(d + 1, ip, 4);
	d[5] = (uint8_t)port;
	d[6] = (uint8_t)(port >> 8);
	hmac2('s', msg, PADLINK_SAY - PADLINK_TAG, tag);
	memcpy(d + 7, tag, PADLINK_TAG);
}
bool padlink_said(const uint8_t *msg, size_t n, const uint8_t nonce[PADLINK_NONCE], enum padlink_state *s, uint8_t ip[4], uint16_t *port)
{
	uint8_t tag[32];
	const uint8_t *d = msg + PADLINK_NONCE;

	if (n != PADLINK_SAY || !same(msg, nonce, PADLINK_NONCE)) return false;
	hmac2('s', msg, PADLINK_SAY - PADLINK_TAG, tag);
	if (!same(tag, d + 7, PADLINK_TAG)) return false;
	*s = (enum padlink_state)d[0];
	memcpy(ip, d + 1, 4);
	*port = (uint16_t)(d[5] | d[6] << 8);
	return true;
}
