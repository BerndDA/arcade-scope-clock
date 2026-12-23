/*
 * A file from a server in the home network into RAM, over plain HTTP (tools/serve.py; docs/network-files-plan.md).
 * One at a time. lwIP's callbacks write into the caller's memory while it runs: it must stay the caller's until
 * fetch_poll() says it is over, or fetch_stop() was called.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum fetch_state { FETCH_IDLE, FETCH_BUSY, FETCH_DONE, FETCH_FAILED };

/* url: http://host[:port]/path. At most max bytes; the server has to say the length. Stops one that still runs */
void fetch_start(const char *url, uint8_t *to, uint32_t max);
/* From the main loop: also gives up when nothing came for 5 s */
enum fetch_state fetch_poll(void);
void fetch_stop(void);
uint32_t fetch_got(void);         /* bytes so far */
uint32_t fetch_size(void);        /* the whole file's, 0 until the server said it */
const char *fetch_error(void);    /* after FETCH_FAILED */

/* @fetch URL: one into the modes' shared RAM, and how long it took. The scene waits meanwhile */
void fetch_command(const char *url);
