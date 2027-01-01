/*
 * A file from a server in the home network into RAM, over plain HTTP (tools/serve.py; docs/network-files-plan.md).
 * One at a time. lwIP's callbacks write into the caller's memory while it runs: it must stay the caller's until
 * fetch_poll() says it is over, or fetch_stop() was called.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum fetch_state { FETCH_IDLE, FETCH_BUSY, FETCH_DONE, FETCH_FAILED };

/* url: http://host[:port]/path; host "stick": the stick, if files.h has one now, else as "files": the gamepad's card, else the server; "pad": only the gamepad (files.h); "keep": only the stick's slots, within a session (keep.h). At most max bytes; the server has to say the length. Stops one that still runs */
void fetch_start(const char *url, uint8_t *to, uint32_t max);
/* One larger than its memory: its bytes go round in n bytes (at least 16 KB) of it, the i-th to ring[i % n]. The server waits
 * when that is full, until fetch_used() says how many more aren't needed any longer */
void fetch_stream(const char *url, uint8_t *ring, uint32_t n);
void fetch_used(uint32_t n);
/* The other way: n bytes (a few hundred at most; copied when it is connected) to be stored there. DONE: they are */
void fetch_put(const char *url, const uint8_t *data, uint32_t n);
uint32_t fetch_turn(void);        /* counts the fetches: the same number as after one's own, and it is still that */
/* From the main loop: also gives up when nothing came for 5 s */
enum fetch_state fetch_poll(void);
void fetch_stop(void);
uint32_t fetch_got(void);         /* bytes so far */
uint32_t fetch_size(void);        /* the whole file's, 0 until the server said it */
const char *fetch_error(void);    /* after FETCH_FAILED */

/* @fetch URL: one into the modes' shared RAM, and how long it took. The scene waits meanwhile */
void fetch_command(const char *url);
