/* The VICE link, see vice_link.h */
#include "vice_link.h"

#include <stddef.h>

#define NREG     0x19
#define LEAD_US  5000     /* handed out this long before it is due (sid_bus.c's queue: 2048 writes) */
#define EARLY_US 200000   /* more than the latency and this ahead: jump back */
#define IDLE_US  500000   /* no record for so long (VICE paused, in its monitor): volume 0 until one comes */
#define WINDOW_US 1000000 /* the margin is judged over this time */
#define BAND_US  1000     /* a margin this near the aim is left alone */
#define LATENCY_MIN 15000 /* the SIDKick needs 10 ms for a new chip model */
#define LATENCY_MAX 200000

#define QSIZE 8192        /* a power of two; 44.1 kHz digis: 186 ms */
static struct {
	uint32_t due;
	uint8_t reg, val;
} q[QSIZE];
static uint32_t q_head, q_tail;

static const struct vl_ops *ops;
static uint32_t out_hz;

static bool active;
static uint8_t start_n;             /* bytes of "SIDB" seen, outside a session */
static uint8_t rec[4], rec_n;

static uint32_t clock_hz, rate_hz;
static int32_t latency;
static uint8_t regs[NREG];          /* as VICE wrote them */
static uint16_t freq_out[3];        /* as sent, at our PHI2 */

static bool running;                /* due is set: a record came since the reset */
static uint32_t due;                /* of the last record */
static uint64_t frac;               /* what's left of it below 1 us, in 1/rate_hz */
static int32_t slew;                /* us the due times still have to move */
static int32_t win_min;
static uint32_t win_start;

static uint32_t last_rx;
static bool muted;
static struct vl_stats stats;

static void stats_clear(void)
{
	stats = (struct vl_stats){.margin_min = INT32_MAX, .margin_max = INT32_MIN};
}

void vl_init(const struct vl_ops *o, uint32_t out_clock_hz)
{
	ops = o;
	out_hz = out_clock_hz;
	active = false;
	start_n = rec_n = 0;
	q_head = q_tail = 0;
	stats_clear();
}

static void restart(void)
{
	q_head = q_tail;
	running = false;
	muted = false;
	for (int i = 0; i < NREG; i++) regs[i] = 0;
	for (int i = 0; i < 3; i++) freq_out[i] = 0;
	ops->reset();
}

static void end(void)
{
	if (active) restart();
	active = false;
	start_n = rec_n = 0;
}

static void new_window(uint32_t now)
{
	win_start = now;
	win_min = INT32_MAX;
}

/* Move all due times: what is queued and what comes */
static void jump(int32_t us, uint32_t now)
{
	due += (uint32_t)us;
	for (uint32_t i = q_head; i != q_tail; i++) q[i % QSIZE].due += (uint32_t)us;
	slew = 0;
	new_window(now);
}

/* A record dt cycles after the last: its due time, and how it fits the real one */
static void advance(uint32_t dt, uint32_t now)
{
	if (!running) {
		running = true;
		due = now + (uint32_t)latency;
		frac = 0;
		slew = 0;
		new_window(now);
		return;
	}
	frac += (uint64_t)dt * 1000000u;
	due += (uint32_t)(frac / rate_hz);
	frac %= rate_hz;
	if (slew > 0) {
		due++;
		slew--;
	} else if (slew < 0 && dt) {
		due--;
		slew++;
	}

	int32_t m = (int32_t)(due - now);
	if (m < stats.margin_min) stats.margin_min = m;
	if (m > stats.margin_max) stats.margin_max = m;
	if (m < 0) {
		/* Too late. What is queued was due before it: it keeps its time */
		stats.late++;
		due = now + (uint32_t)latency;
		slew = 0;
		new_window(now);
	} else if (m > latency + EARLY_US) {
		stats.early++;
		jump(latency - m, now);
	} else {
		if (m < win_min) win_min = m;
		if (now - win_start >= WINDOW_US) {
			int32_t err = latency / 2 - win_min;
			slew = err > BAND_US || err < -BAND_US ? err : 0;
			new_window(now);
		}
	}
}

static void put(uint8_t reg, uint8_t val)
{
	if (q_tail - q_head >= QSIZE) return;   /* vl_room() keeps it from happening */
	q[q_tail % QSIZE].due = due;
	q[q_tail % QSIZE].reg = reg;
	q[q_tail % QSIZE].val = val;
	q_tail++;
}

/* The frequencies are for VICE's clock: scaled to the SID's here, as c64.c does for tunes */
static void write_reg(uint8_t r, uint8_t v)
{
	stats.writes++;
	regs[r] = v;
	if (r < 21 && r % 7 < 2) {
		int voice = r / 7, base = voice * 7;
		uint32_t f = regs[base] | (uint32_t)regs[base + 1] << 8;
		uint32_t s = (uint32_t)(((uint64_t)f * clock_hz + out_hz / 2) / out_hz);
		if (s > 0xFFFF) s = 0xFFFF;
		if ((s & 0xFF) != (freq_out[voice] & 0xFFu)) put((uint8_t)base, (uint8_t)s);
		if (s >> 8 != freq_out[voice] >> 8) put((uint8_t)(base + 1), (uint8_t)(s >> 8));
		freq_out[voice] = (uint16_t)s;
	} else {
		put(r, v);
	}
}

static void record(uint32_t now)
{
	uint8_t op = rec[0];
	uint32_t arg = rec[1] | (uint32_t)rec[2] << 8 | (uint32_t)rec[3] << 16;

	if (op < NREG) {
		advance(arg >> 8, now);
		write_reg(op, rec[1]);
		return;
	}
	switch (op) {
	case VL_HELLO:
		if (arg != VL_PROTOCOL) {
			ops->say("SID bridge: this VICE speaks another protocol, update the bridge or VICE");
			end();
			break;
		}
		ops->say("SID bridge: hello VICE");
		break;
	case VL_WAIT:
		advance(arg, now);
		break;
	case VL_CLOCK:
		if (arg) clock_hz = rate_hz = arg;
		break;
	case VL_RATE:
		if (arg) rate_hz = arg;
		break;
	case VL_LATENCY:
		latency = (int32_t)(arg < LATENCY_MIN ? LATENCY_MIN : arg > LATENCY_MAX ? LATENCY_MAX : arg);
		break;
	case VL_MODEL:
		ops->model(arg != 0);
		break;
	case VL_RESET:
		restart();
		break;
	default:   /* VL_END, or out of step */
		end();
		break;
	}
}

/* A write makes up to two queue entries (a frequency's carry) */
int vl_room(void)
{
	uint32_t n = QSIZE - (q_tail - q_head);
	return n < 4 ? 0 : (int)((n - 2) / 2 * 4);
}

void vl_rx(const uint8_t *buf, int n, uint32_t now)
{
	static const char start[4] = {'S', 'I', 'D', 'B'};

	if (n > 0 && active) {
		last_rx = now;
		if (muted) {   /* it goes on */
			muted = false;
			running = false;   /* the pause isn't a delay */
			if (q_head == q_tail) ops->write(now, 0x18, regs[0x18]);
		}
	}
	for (int i = 0; i < n; i++) {
		if (active) {
			rec[rec_n++] = buf[i];
			if (rec_n == 4) {
				rec_n = 0;
				record(now);
			}
		} else if (buf[i] == start[start_n]) {
			if (++start_n == 4) {
				start_n = rec_n = 0;
				active = true;
				clock_hz = rate_hz = 985248;
				latency = 40000;
				last_rx = now;
				restart();
				stats_clear();
			}
		} else {
			start_n = buf[i] == start[0];
		}
	}
}

void vl_poll(uint32_t now)
{
	if (!active) return;
	while (q_head != q_tail && (int32_t)(q[q_head % QSIZE].due - now) < LEAD_US) {
		ops->write(q[q_head % QSIZE].due, q[q_head % QSIZE].reg, q[q_head % QSIZE].val);
		q_head++;
	}
	if (!muted && q_head == q_tail && now - last_rx > IDLE_US) {
		muted = true;
		ops->write(now, 0x18, 0);
	}
}

void vl_disconnect(void)
{
	end();
}

bool vl_active(void)
{
	return active;
}

void vl_get_stats(struct vl_stats *st, bool reset)
{
	*st = stats;
	if (reset) stats_clear();
}
