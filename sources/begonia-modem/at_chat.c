// SPDX-License-Identifier: GPL-2.0
/* at_chat <dev> <timeout_s> <cmd>...  - send AT commands, print replies */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	struct termios t;
	int fd;
	double to;

	if (argc < 4) {
		fprintf(stderr, "usage: %s dev timeout cmd...\n", argv[0]);
		return 2;
	}
	fd = open(argv[1], O_RDWR | O_NOCTTY | O_NONBLOCK);
	if (fd < 0) {
		perror(argv[1]);
		return 1;
	}
	if (!tcgetattr(fd, &t)) {
		cfmakeraw(&t);
		tcsetattr(fd, TCSANOW, &t);
	}
	to = atof(argv[2]);
	for (int i = 3; i < argc; i++) {
		char buf[4096], acc[16384] = "";
		size_t al = 0;
		double end = now() + to;

		if (!strncmp(argv[i], "SLEEP:", 6)) {
			end = now() + atof(argv[i] + 6);
			printf(".. listening %s s\n", argv[i] + 6);
		} else {
			dprintf(fd, "%s\r", argv[i]);
		}
		if (strncmp(argv[i], "SLEEP:", 6))
			printf(">> %s\n", argv[i]);
		while (now() < end) {
			struct pollfd p = { fd, POLLIN, 0 };
			ssize_t r;

			if (poll(&p, 1, 100) <= 0)
				continue;
			r = read(fd, buf, sizeof(buf) - 1);
			if (r <= 0)
				continue;
			buf[r] = 0;
			if (al + r < sizeof(acc) - 1) {
				memcpy(acc + al, buf, r);
				al += r;
				acc[al] = 0;
			}
			if (strncmp(argv[i], "SLEEP:", 6) &&
			    (strstr(acc, "\r\nOK\r\n") || strstr(acc, "ERROR")))
				break;
		}
		for (char *c = acc; *c; c++)
			if (*c == '\r')
				*c = ' ';
		printf("%s\n", acc);
		fflush(stdout);
	}
	return 0;
}
