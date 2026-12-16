/*
 * The clock's end of VICE's SID link without the clock, to test VICE (make fake): a
 * pseudo-terminal with the clock's own vice_link.c behind it. It prints the port's name; what
 * the SID would get goes to a file, a line per write: time in us since the first, register,
 * value (hex).
 *   build-host/fake_clock writes.txt     then: x64sc -sidengine 9 -sidbridgedev <port>
 */
#define _DARWIN_C_SOURCE
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "vice_link.h"

static FILE *log_file;
static int fd;
static volatile sig_atomic_t stop;

static uint32_t now_us(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint32_t)((uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u);
}

static void o_write(uint32_t due, uint8_t reg, uint8_t val)
{
	fprintf(log_file, "%u %02x %02x\n", due, reg, val);
}

static void o_reset(void) { fprintf(log_file, "# %u reset\n", now_us()); }
static void o_model(bool m) { fprintf(log_file, "# %u model %s\n", now_us(), m ? "8580" : "6581"); }

static void o_say(const char *t)
{
	char b[256];
	int n = snprintf(b, sizeof b, "%s\r\n", t);
	if (write(fd, b, (size_t)n) < 0) perror("write");
}

static void on_signal(int s) { (void)s; stop = 1; }

int main(int argc, char **argv)
{
	static const struct vl_ops ops = {o_write, o_reset, o_model, o_say};
	uint8_t buf[256];
	struct termios t;

	if (argc != 2 || !(log_file = fopen(argv[1], "w"))) {
		fprintf(stderr, "usage: fake_clock <file>\n");
		return 1;
	}
	fd = posix_openpt(O_RDWR | O_NOCTTY);
	if (fd < 0 || grantpt(fd) || unlockpt(fd)) {
		perror("pty");
		return 1;
	}
	printf("%s\n", ptsname(fd));
	fflush(stdout);
	int keep = open(ptsname(fd), O_RDWR | O_NOCTTY);   /* so it survives without a reader */
	tcgetattr(keep, &t);
	cfmakeraw(&t);
	tcsetattr(keep, TCSANOW, &t);
	fcntl(fd, F_SETFL, O_NONBLOCK);
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	static struct vl_write queue[8192];
	vl_init(&ops, 986842u, 5000, queue, 8192);
	uint32_t last = now_us();
	while (!stop) {
		int room = vl_room();
		ssize_t n = room > 0 ? read(fd, buf, (size_t)(room < (int)sizeof buf ? room : (int)sizeof buf)) : 0;
		if (n > 0) vl_rx(buf, (int)n, now_us());
		vl_poll(now_us());
		if (n <= 0) usleep(200);
		if (now_us() - last >= 1000000) {
			struct vl_stats st;
			last += 1000000;
			vl_get_stats(&st, true);
			if (vl_active())
				fprintf(stderr, "%u writes, %u late, %u early, margin %d to %d us\n", st.writes, st.late,
				        st.early, st.margin_min, st.margin_max);
		}
	}
	fclose(log_file);
	return 0;
}
