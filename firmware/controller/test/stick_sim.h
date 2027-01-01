/* A USB stick for the tests (keep.h, stick.h): a session when it is wanted, 3 s until it is ready; its memory is written all over while
 * something comes from it. The test's fetch_start() says sim_at = keep_ready(), SIM_NOW is its time, fs its fetch_state */
#include "keep.h"
#include "stick.h"

static bool sim_stick, sim_pulled, sim_gone, sim_session, sim_at;
static uint64_t sim_since, sim_left;     /* left: the SIDKick starts anew, as a SID */
static uint8_t *sim_mem, sim_dirt;
static uint32_t sim_n;
static int sim_sessions, sim_small;
static enum fetch_state fs;

bool keep_expected(void) { return sim_stick && !sim_gone; }
bool keep_ready(void) { return sim_session && !sim_gone && SIM_NOW - sim_since > 3000000; }
void keep_again(void) { sim_gone = false; }
void keep_leave(void)
{
	if (!sim_session) return;
	sim_session = false;
	sim_left = SIM_NOW;
	if (sim_at && fs == FETCH_BUSY) fs = FETCH_FAILED;
	sim_mem = NULL;
}
bool stick_memory(uint8_t *at, uint32_t n)
{
	sim_mem = at;
	sim_n = n < STICK_MEM ? n : STICK_MEM;
	sim_small += n < STICK_MEM;
	return n >= STICK_LEAST;
}
/* Every pass, as main.c and keep.c */
static void sim_pass(bool wants)
{
	if (sim_session && (!wants || sim_gone)) keep_leave();
	else if (!sim_session && wants && keep_expected()) { sim_session = true; sim_since = SIM_NOW; sim_sessions++; }
	if (sim_at && sim_mem && fs == FETCH_BUSY) memset(sim_mem, ++sim_dirt, sim_n);
	if (sim_at && sim_pulled && fs == FETCH_BUSY) { fs = FETCH_FAILED; sim_gone = true; }
}
