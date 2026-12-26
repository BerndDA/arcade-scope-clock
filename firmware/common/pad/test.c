/* padlink.c on the Mac: SHA-256's HMAC against Python's (Makefile), messages there and back, none that was changed */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "padlink.h"

#define CHECK(c) do { if (!(c)) { printf("padlink: line %d\n", __LINE__); return 1; } } while (0)

int main(int argc, char **argv)
{
	uint8_t out[32], nonce[16], n2[16], m[PADLINK_ASK], s[PADLINK_SAY], ip[4] = {192, 168, 1, 77}, ip2[4];
	char ssid[33], pass[65], a[33], b[65];
	enum padlink_state st;
	uint16_t port;

	if (argc > 1) {       /* the HMAC of a text, for the comparison */
		padlink_hmac(argv[1], strlen(argv[1]), out);
		for (int i = 0; i < 32; i++) printf("%02x", out[i]);
		return printf("\n") < 0;
	}
	for (int r = 0; r < 20000; r++) {
		memset(ssid, 0, sizeof ssid);
		memset(pass, 0, sizeof pass);
		for (int i = rand() % 33; i > 0; i--) ssid[i - 1] = (char)(1 + rand() % 255);
		for (int i = rand() % 65; i > 0; i--) pass[i - 1] = (char)(1 + rand() % 255);
		for (int i = 0; i < 16; i++) nonce[i] = (uint8_t)rand();
		padlink_ask(m, nonce, ssid, pass);
		CHECK(padlink_asked(m, sizeof m, n2, a, b) && !strcmp(a, ssid) && !strcmp(b, pass) && !memcmp(nonce, n2, 16));
		if (strlen(pass) > 7) for (size_t i = 0; i + strlen(pass) <= sizeof m; i++) CHECK(memcmp(m + i, pass, strlen(pass)));
		m[rand() % PADLINK_ASK] ^= (uint8_t)(1 << rand() % 8);
		CHECK(!padlink_asked(m, sizeof m, n2, a, b) && !padlink_asked(m, sizeof m - 1, n2, a, b));
		padlink_say(s, nonce, PADLINK_SERVES, ip, PADLINK_PORT);
		CHECK(padlink_said(s, sizeof s, nonce, &st, ip2, &port) && st == PADLINK_SERVES && !memcmp(ip, ip2, 4) && port == PADLINK_PORT);
		n2[0] = (uint8_t)(nonce[0] + 1);
		memcpy(n2 + 1, nonce + 1, 15);
		CHECK(!padlink_said(s, sizeof s, n2, &st, ip2, &port));
		s[rand() % PADLINK_SAY] ^= (uint8_t)(1 << rand() % 8);
		CHECK(!padlink_said(s, sizeof s, nonce, &st, ip2, &port));
	}
	printf("padlink: ok\n");
	return 0;
}
