// SPDX-License-Identifier: GPL-2.0
/*
 * call_dial <dev> <number> <seconds>
 *
 * Test tool for an outgoing call on the MT6785 (LR13) modem with a reliable
 * early hang-up. ModemManager must be stopped (same AT channel).
 * Enables the MediaTek call progress URC (+ECPI, as the stock RIL does), dials
 * and hangs up at the first sign of the other side: ECPI ALERT (2),
 * PROGRESS (5), CONNECTED (6), or after <seconds>. A pending ATD is aborted by
 * sending any character (V.250), then AT+CHUP. Exit 0 if the modem confirmed
 * the hang-up (or the call ended by itself), 3 if it did not answer.
 * Prints every line from the modem with a timestamp.
 */
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static double t0;
static int fd;

static double now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void send_raw(const char *s)
{
	size_t n = strlen(s);

	if (write(fd, s, n) != (ssize_t)n)
		perror("write");
}

static void send_cmd(const char *cmd)
{
	printf("%8.3f >> %s\n", now() - t0, cmd);
	fflush(stdout);
	send_raw(cmd);
	send_raw("\r");
}

/* read one line, return 1 if a line was read before deadline */
static int read_line(char *line, size_t sz, double deadline)
{
	size_t len = 0;

	while (now() < deadline) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		char c;

		if (poll(&p, 1, 100) <= 0)
			continue;
		if (read(fd, &c, 1) != 1)
			continue;
		if (c == '\r' || c == '\n') {
			if (len) {
				line[len] = 0;
				printf("%8.3f << %s\n", now() - t0, line);
				fflush(stdout);
				return 1;
			}
		} else if (len < sz - 1) {
			line[len++] = c;
		}
	}
	return 0;
}

/* wait for a final result; return 1 on OK/ERROR-ish final, 0 on timeout */
static int wait_final(double secs)
{
	double end = now() + secs;
	char line[512];

	while (read_line(line, sizeof(line), end))
		if (!strcmp(line, "OK") || strstr(line, "ERROR") ||
		    !strcmp(line, "NO CARRIER"))
			return 1;
	return 0;
}

static int hangup(const char *why)
{
	printf("%8.3f HANGUP: %s\n", now() - t0, why);
	fflush(stdout);
	send_raw("\r");		/* aborts a pending ATD */
	usleep(200000);
	send_cmd("AT+CHUP");
	if (wait_final(3))
		return 0;
	send_cmd("ATH");
	return wait_final(3) ? 0 : 3;
}

int main(int argc, char **argv)
{
	struct termios t;
	char line[512], cmd[64];
	double end;
	int type;

	if (argc != 4) {
		fprintf(stderr, "usage: %s dev number seconds\n", argv[0]);
		return 2;
	}
	fd = open(argv[1], O_RDWR | O_NOCTTY);
	if (fd < 0) {
		perror(argv[1]);
		return 1;
	}
	tcgetattr(fd, &t);
	cfmakeraw(&t);
	tcsetattr(fd, TCSANOW, &t);
	t0 = now();
	send_cmd("AT+ECPI=4294967295");
	wait_final(2);
	send_cmd("AT+CMEE=2");
	wait_final(2);
	snprintf(cmd, sizeof(cmd), "ATD%s;", argv[2]);
	send_cmd(cmd);
	end = now() + atof(argv[3]);
	while (now() < end) {
		if (!read_line(line, sizeof(line), end))
			break;
		if (sscanf(line, "+ECPI: %*d,%d", &type) == 1) {
			if (type == 2)
				return hangup("ECPI alert");
			if (type == 5)
				return hangup("ECPI progress");
			if (type == 6)
				return hangup("ECPI connected");
			if (type == 133 || type == 1) {
				printf("%8.3f call ended by the network\n", now() - t0);
				send_cmd("AT+CEER");
				wait_final(3);
				return 0;
			}
		}
		if (!strcmp(line, "NO CARRIER") || !strcmp(line, "BUSY") ||
		    strstr(line, "ERROR")) {
			send_cmd("AT+CEER");
			wait_final(3);
			return 0;
		}
	}
	return hangup("timeout");
}
