/* stations.c: the clock's own list, and playlists from the server, good and bad (make check) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stations.h"

static int bad;
#define OK(c) do { if (!(c)) { printf("stations_test: line %d: %s\n", __LINE__, #c); bad++; } } while (0)

/* On the heap, just as long as it is: the sanitizer sees a step too far */
static bool reads(const char *s)
{
	char *p = strdup(s);
	const bool r = stations_read(p);
	free(p);
	return r;
}

int main(int argc, char **argv)
{
	static char big[60000];
	OK(stations_count() == 8 && stations_find("GAY FM") == 7 && !strcmp(stations_url(6), "http://dispatcher.rndfnk.com/hr/youfm/live/mp3/high"));
	OK(!reads("") && !reads("#EXTM3U\n#EXTINF:-1,No address") && !reads("https://a.de/x\n") && !reads("http://\n") && stations_count() == 8);

	if (argc > 1) {                      /* tools/radio.m3u, as serve.py serves it: the clock's own is the same */
		FILE *f = fopen(argv[1], "rb");
		char urls[8][100];
		for (int i = 0; i < 8; i++) snprintf(urls[i], sizeof urls[i], "%s", stations_url(i));
		big[f ? fread(big, 1, sizeof big - 1, f) : 0] = 0;
		if (f) fclose(f);
		OK(reads(big) && stations_count() >= 8);
		for (int i = 0; i < 8; i++) OK(!strcmp(stations_url(i), urls[i]));
	}

	OK(reads("\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:-1 tvg-id=\"x\", Radio K\xC3\xB6ln\r\nhttp://a.de:8000/x?y=1,2\r\n\r\nhttp://b.de:80/z") && stations_count() == 2);
	OK(!strcmp(stations_name(0), "Radio K\xC3\xB6ln") && !strcmp(stations_url(0), "http://a.de:8000/x?y=1,2") && !strcmp(stations_name(1), "b.de"));
	OK(stations_find("b.de") == 1 && stations_find("nobody") == -1 && stations_find_url("http://b.de:80/z") == 1 && stations_find_url("") == -1);
	OK(!*stations_name(2) && !*stations_url(-1));
	/* The name of an address that is left out isn't the next one's; a long one isn't cut within a letter */
	OK(reads("#EXTINF:-1,Long 4567890123456789012345678901234567\xC3\xB6\xC3\xB6\nhttp://c.de/\n"));
	const char *n = stations_name(0);
	OK(strlen(n) < STATION_NAME && ((unsigned char)n[strlen(n) - 1] == 0xB6 || (unsigned char)n[strlen(n) - 1] < 0x80));

	int at = 0;                          /* too many, too long */
	for (int i = 0; i < 100; i++) at += sprintf(big + at, "#EXTINF:-1,S%d\nhttp://s.de/%d\n", i, i);
	OK(reads(big) && stations_count() == STATIONS_MAX && stations_find("S31") == 31);
	for (int i = at = 0; i < 40; i++) at += sprintf(big + at, "http://s.de/%0300d\n", i);
	OK(reads(big) && stations_count() == 9);

	unsigned r = 1;                      /* damaged ones */
	for (int k = 0; k < 20000; k++) {
		char s[200] = "#EXTM3U\n#EXTINF:-1,One\nhttp://a.de/1\n#EXTINF:-1,Two\nhttp://b.de/2\n";
		const int len = (int)strlen(s);
		for (int i = 0; i < 4; i++) { r = r * 1103515245u + 12345u; s[(r >> 8) % (unsigned)len] = "\n\r,#:\0h/"[r >> 28 & 7]; }
		reads(s);
		for (int i = 0; i < stations_count(); i++) OK(strlen(stations_name(i)) < STATION_NAME && !strncmp(stations_url(i), "http://", 7));
	}
	if (!bad) printf("stations_test: ok\n");
	return bad != 0;
}
