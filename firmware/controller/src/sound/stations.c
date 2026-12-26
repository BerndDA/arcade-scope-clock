/* The web radio's stations, see stations.h */
#include "stations.h"

#include <string.h>

static const char own[] =              /* without a server: tools/radio.m3u as it was */
	"#EXTINF:-1,80s80s\nhttp://streams.80s80s.de/web/mp3-128/streams.80s80s.de/\n"
	"#EXTINF:-1,80s80s Party\nhttp://streams.80s80s.de/party/mp3-128/streams.80s80s.de/\n"
	"#EXTINF:-1,80s80s Depeche Mode\nhttp://streams.80s80s.de/dm/mp3-128/streams.80s80s.de/\n"
	"#EXTINF:-1,90s90s Hits\nhttp://streams.90s90s.de/pop/mp3-128/streams.90s90s.de/\n"
	"#EXTINF:-1,90s90s Eurodance\nhttp://streams.90s90s.de/eurodance/mp3-128/radiode/\n"
	"#EXTINF:-1,90s90s Techno\nhttp://streams.90s90s.de/techno/mp3-128/radiode/\n"
	"#EXTINF:-1,YOU FM\nhttp://dispatcher.rndfnk.com/hr/youfm/live/mp3/high\n"
	"#EXTINF:-1,GAY FM\nhttp://icepool.silvacast.com/GAYFM.mp3\n";

static char text[STATIONS_TEXT];       /* name, 0, address, 0, ... */
static struct { unsigned short name, url; } list[STATIONS_MAX];
static int count;

/* Goes through a playlist; keep: into the list, else only counts */
static int go(const char *p, bool keep)
{
	const char *name = NULL;
	size_t name_n = 0, at = 0;
	int n = 0;

	while (*p) {
		size_t len = strcspn(p, "\r\n");
		if (!strncmp(p, "#EXTINF:", 8)) {
			const char *c = memchr(p, ',', len);
			name = c ? c + 1 : NULL;
			name_n = c ? len - (size_t)(name - p) : 0;
			while (name_n && *name == ' ') { name++; name_n--; }
			if (name_n >= STATION_NAME) name_n = STATION_NAME - 1;
			while (name_n == STATION_NAME - 1 && name_n && (name[name_n] & 0xC0) == 0x80) name_n--;   /* not within a letter */
		} else if (len > 7 && !strncmp(p, "http://", 7)) {
			if (!name_n) {   /* its host, then */
				name = p + 7;
				name_n = strcspn(name, "/:\r\n");
				if (name_n >= STATION_NAME) name_n = STATION_NAME - 1;
			}
			if (n < STATIONS_MAX && at + name_n + len + 2 <= STATIONS_TEXT) {
				if (keep) {
					list[n].name = (unsigned short)at;
					memcpy(text + at, name, name_n);
					text[at + name_n] = 0;
					list[n].url = (unsigned short)(at + name_n + 1);
					memcpy(text + list[n].url, p, len);
					text[list[n].url + len] = 0;
				}
				at += name_n + len + 2;
				n++;
			}
			name_n = 0;
		}
		p += len;
		p += strspn(p, "\r\n");
	}
	return n;
}

bool stations_read(const char *m3u)
{
	if (!go(m3u, false)) return false;
	count = go(m3u, true);
	return true;
}

int stations_count(void)
{
	if (!count) stations_read(own);
	return count;
}
const char *stations_name(int i) { return i >= 0 && i < stations_count() ? text + list[i].name : ""; }
const char *stations_url(int i) { return i >= 0 && i < stations_count() ? text + list[i].url : ""; }

int stations_find(const char *name)
{
	for (int i = 0; i < stations_count(); i++) if (!strcmp(stations_name(i), name)) return i;
	return -1;
}
int stations_find_url(const char *url)
{
	for (int i = 0; i < stations_count(); i++) if (!strcmp(stations_url(i), url)) return i;
	return -1;
}
