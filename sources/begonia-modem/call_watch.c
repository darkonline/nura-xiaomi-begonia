// SPDX-License-Identifier: GPL-2.0
/*
 * call_watch <dev> <seconds> [init AT command]...
 *
 * Test tool for incoming calls on the MT6785 (LR13) modem: sends the init
 * commands, then prints every line from the modem with a timestamp. On the
 * MediaTek incoming call approval URC
 *     +EAIC: <call id>,<number>,<type>,<call mode>,<seq no>
 * it approves the call like the stock RIL (RmcCallControlCommonRequestHandler::
 * requestSetCallIndication: "AT+EAIC=%d,%d,%d" = allow 0, call id, seq no).
 * It never answers or places a call.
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

static double now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void send_cmd(int fd, const char *cmd)
{
	char buf[256];
	int n = snprintf(buf, sizeof(buf), "%s\r", cmd);

	printf("%8.3f >> %s\n", now() - t0, cmd);
	fflush(stdout);
	if (write(fd, buf, n) != n)
		perror("write");
}

static void handle_line(int fd, char *line)
{
	int id, seq, type, mode;
	char num[64];

	printf("%8.3f << %s\n", now() - t0, line);
	fflush(stdout);
	if (strncmp(line, "+EAIC:", 6))
		return;
	num[0] = 0;
	/* +EAIC: 1,"+7...",145,0,1 */
	if (sscanf(line + 6, " %d,\"%63[^\"]\",%d,%d,%d", &id, num, &type, &mode, &seq) == 5 ||
	    sscanf(line + 6, " %d,,%d,%d,%d", &id, &type, &mode, &seq) == 4) {
		char cmd[64];

		snprintf(cmd, sizeof(cmd), "AT+EAIC=0,%d,%d", id, seq);
		send_cmd(fd, cmd);
	} else {
		printf("         (could not parse +EAIC)\n");
	}
}

int main(int argc, char **argv)
{
	struct termios t;
	char line[512];
	size_t len = 0;
	double end;
	int fd, i;

	if (argc < 3) {
		fprintf(stderr, "usage: %s dev seconds [AT command]...\n", argv[0]);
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
	end = t0 + atof(argv[2]);
	for (i = 3; i < argc; i++) {
		send_cmd(fd, argv[i]);
		usleep(300000);
	}
	while (now() < end) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		char c;

		if (poll(&p, 1, 500) <= 0)
			continue;
		if (read(fd, &c, 1) != 1)
			continue;
		if (c == '\r' || c == '\n') {
			if (len) {
				line[len] = 0;
				handle_line(fd, line);
				len = 0;
			}
		} else if (len < sizeof(line) - 1) {
			line[len++] = c;
		}
	}
	close(fd);
	return 0;
}
