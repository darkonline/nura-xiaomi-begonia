/* begonia debug: hold CCCI char ports open and hexdump what the modem sends */
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	struct pollfd p[16];
	int n = 0, i, secs = atoi(argv[1]);
	time_t end = time(NULL) + secs;

	for (i = 2; i < argc && n < 16; i++) {
		p[n].fd = open(argv[i], O_RDWR | O_NONBLOCK);
		p[n].events = POLLIN;
		printf("open %s: %d\n", argv[i], p[n].fd);
		if (p[n].fd >= 0)
			n++;
	}
	fflush(stdout);
	while (time(NULL) < end) {
		if (poll(p, n, 500) <= 0)
			continue;
		for (i = 0; i < n; i++) {
			if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL))
				p[i].events = 0;
			unsigned char buf[4096];
			ssize_t r, k;

			if (!(p[i].revents & POLLIN))
				continue;
			r = read(p[i].fd, buf, sizeof(buf));
			if (r < 0) {
				p[i].events = 0;
				printf("fd%d read error, ignoring\n", i);
				continue;
			}
			printf("fd%d read %zd:", i, r);
			for (k = 0; k < r && k < 128; k++)
				printf("%s%02x", k % 16 ? " " : "\n  ", buf[k]);
			printf("\n");
			fflush(stdout);
		}
	}
	return 0;
}
