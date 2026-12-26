/*
 * The web radio's stations: a list of its own, until one comes from the server or the gamepad's card (radio.txt, an M3U
 * playlist that tools/serve.py makes of tools/radio.m3u; fetched by roms.c, behind the games' list).
 */
#pragma once

#include <stdbool.h>

#define STATIONS_MAX  32
#define STATIONS_TEXT 3072     /* their names and addresses; serve.py leaves out what doesn't fit */
#define STATION_NAME  40       /* with the 0; UTF-8 */

int stations_count(void);              /* at least 1 */
const char *stations_name(int i);
const char *stations_url(int i);
int stations_find(const char *name);   /* -1: not in the list */
int stations_find_url(const char *url);
/* Another list instead. False: no station in it, the old one stays */
bool stations_read(const char *m3u);
