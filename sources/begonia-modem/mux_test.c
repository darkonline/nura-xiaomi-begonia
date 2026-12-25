// SPDX-License-Identifier: GPL-2.0
/*
 * mux_test: 3GPP TS 27.010 basic-mode multiplexer test client for the
 * MT6785 (LR13) modem AT channel (ttyC0), like the stock gsm0710muxd
 * (-f 512 -m basic). ModemManager must be stopped.
 *
 * Stock DLC map (gsm0710muxd table), SIM1: 2 cmd4, 3 noti (URC), 4 cmd1,
 * 5 cmd2, 26 cmd3, 61 atci1, 60 cmd7, 59 cmd8, 58 cmd9, 43 cmd10, 6 cmd11.
 *
 *   mux_test DEV SECS DLC:CMD...          run AT commands on DLCs, log all
 *   mux_test DEV dial DLC NUMBER SECS     test call on DLC with early hang-up
 *
 * Dial: AT+ECPI=4294967295 on every open DLC, ATD on DLC, hang up on the
 * first ECPI ALERT (2) / PROGRESS (5) / CONNECTED (6) or after SECS:
 * AT+CHUP on another DLC (4, or 2 if dialing on 4). Always closes the
 * multiplexer (DISC + CLD) at the end. Exit 3 if the hang-up was not
 * confirmed.
 */
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define F 0xF9
static int fd;
static double t0;
static unsigned char crctab[256];
static int opened[64];

static double now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void crc_init(void)
{
	for (int i = 0; i < 256; i++) {
		unsigned char c = i;

		for (int j = 0; j < 8; j++)
			c = (c & 1) ? (c >> 1) ^ 0xE0 : c >> 1;
		crctab[i] = c;
	}
}

static unsigned char fcs(const unsigned char *p, int n)
{
	unsigned char c = 0xFF;

	while (n--)
		c = crctab[c ^ *p++];
	return 0xFF - c;
}

static void frame(int dlci, unsigned char ctrl, const void *data, int len)
{
	unsigned char b[600];
	int h = 1, n;

	b[0] = F;
	b[h++] = (dlci << 2) | 0x02 | 0x01;	/* C/R=1 from the initiator */
	b[h++] = ctrl;
	if (len < 128) {
		b[h++] = (len << 1) | 1;
	} else {
		b[h++] = (len & 0x7f) << 1;
		b[h++] = len >> 7;
	}
	n = h - 1;
	memcpy(b + h, data, len);
	b[h + len] = fcs(b + 1, n);
	b[h + len + 1] = F;
	if (write(fd, b, h + len + 2) != h + len + 2)
		perror("write");
}

static void send_at(int dlci, const char *cmd)
{
	char buf[256];
	int n = snprintf(buf, sizeof(buf), "%s\r", cmd);

	printf("%8.3f [%d] >> %s\n", now() - t0, dlci, cmd);
	fflush(stdout);
	frame(dlci, 0xEF, buf, n);
}

/* receive state */
static unsigned char rb[2048];
static int rn;
static char line[64][512];
static int ln[64];
static int last_ecpi = -1, ok_seen[64], err_seen[64], ua_seen[64];

static void on_line(int dlci, char *s)
{
	int type;

	printf("%8.3f [%d] << %s\n", now() - t0, dlci, s);
	fflush(stdout);
	if (sscanf(s, "+ECPI: %*d,%d", &type) == 1)
		last_ecpi = type;
	if (!strcmp(s, "OK"))
		ok_seen[dlci]++;
	if (strstr(s, "ERROR") || !strcmp(s, "NO CARRIER") || !strcmp(s, "BUSY"))
		err_seen[dlci]++;
}

static void on_frame(int dlci, unsigned char ctrl, unsigned char *d, int len)
{
	unsigned char c = ctrl & ~0x10;

	if (c == 0x63) {		/* UA */
		ua_seen[dlci] = 1;
		return;
	}
	if (c == 0x0F) {		/* DM */
		printf("%8.3f [%d] DM\n", now() - t0, dlci);
		ua_seen[dlci] = -1;
		return;
	}
	if (c != 0xEF && c != 0x03)
		return;
	if (dlci == 0) {
		if (len)
			printf("%8.3f [0] ctl %02x len %d\n", now() - t0, d[0], len);
		return;
	}
	for (int i = 0; i < len; i++) {
		char ch = d[i];

		if (ch == '\r' || ch == '\n') {
			if (ln[dlci]) {
				line[dlci][ln[dlci]] = 0;
				on_line(dlci, line[dlci]);
				ln[dlci] = 0;
			}
		} else if (ln[dlci] < 511) {
			line[dlci][ln[dlci]++] = ch;
		}
	}
}

static void parse(void)
{
	for (;;) {
		int s = 0, len, h, dlci;

		while (s < rn && rb[s] != F)
			s++;
		while (s + 1 < rn && rb[s + 1] == F)
			s++;	/* skip repeated flags */
		if (s) {
			memmove(rb, rb + s, rn - s);
			rn -= s;
		}
		if (rn < 5)
			return;
		if (rb[3] & 1) {
			len = rb[3] >> 1;
			h = 4;
		} else {
			if (rn < 6)
				return;
			len = (rb[3] >> 1) | (rb[4] << 7);
			h = 5;
		}
		if (len > 1500) {	/* garbage: drop a byte */
			memmove(rb, rb + 1, --rn);
			continue;
		}
		if (rn < h + len + 2)
			return;
		dlci = rb[1] >> 2;
		on_frame(dlci & 63, rb[2], rb + h, len);
		memmove(rb, rb + h + len + 2, rn - (h + len + 2));
		rn -= h + len + 2;
	}
}

static void pump(double secs)
{
	double end = now() + secs;

	while (now() < end) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		int n;

		if (poll(&p, 1, 50) <= 0)
			continue;
		n = read(fd, rb + rn, sizeof(rb) - rn);
		if (n > 0) {
			rn += n;
			parse();
		}
	}
}

/* pump until cond or timeout */
#define WAIT(cond, secs) do { double _e = now() + (secs); \
	while (!(cond) && now() < _e) pump(0.05); } while (0)

static int open_dlc(int d)
{
	ua_seen[d] = 0;
	frame(d, 0x3F, NULL, 0);		/* SABM */
	WAIT(ua_seen[d], 2);
	if (ua_seen[d] != 1) {
		printf("%8.3f DLC %d not opened\n", now() - t0, d);
		return -1;
	}
	if (d) {
		unsigned char msc[4] = { 0xE3, 0x05, (d << 2) | 3, 0x8D };

		frame(0, 0xEF, msc, 4);
		pump(0.1);
	}
	opened[d] = 1;
	printf("%8.3f DLC %d open\n", now() - t0, d);
	return 0;
}

static void mux_close(void)
{
	unsigned char cld[2] = { 0xC3, 0x01 };

	for (int d = 63; d > 0; d--)
		if (opened[d]) {
			ua_seen[d] = 0;
			frame(d, 0x53, NULL, 0);	/* DISC */
			WAIT(ua_seen[d], 1);
		}
	frame(0, 0xEF, cld, 2);
	pump(0.5);
	printf("%8.3f mux closed\n", now() - t0);
}

static int mux_open(void)
{
	char buf[256];
	int n = 0;
	double end;

	write(fd, "AT+CMUX=0,0,5,512\r", 18);
	printf("%8.3f >> AT+CMUX=0,0,5,512\n", now() - t0);
	end = now() + 3;
	while (now() < end) {
		struct pollfd p = { .fd = fd, .events = POLLIN };

		if (poll(&p, 1, 50) > 0) {
			int k = read(fd, buf + n, sizeof(buf) - 1 - n);

			if (k > 0)
				n += k;
			buf[n] = 0;
			if (strstr(buf, "OK") || strstr(buf, "ERROR"))
				break;
		}
	}
	printf("%8.3f << %s\n", now() - t0, buf);
	if (!strstr(buf, "OK"))
		return -1;
	usleep(100000);
	return open_dlc(0);
}

static int dlcs[] = { 2, 3, 4, 5, 26, 6 };

int main(int argc, char **argv)
{
	struct termios t;
	int rc = 0;

	if (argc < 4) {
		fprintf(stderr, "usage: %s DEV SECS DLC:CMD... | DEV dial DLC NUMBER SECS\n", argv[0]);
		return 2;
	}
	crc_init();
	fd = open(argv[1], O_RDWR | O_NOCTTY);
	if (fd < 0) {
		perror(argv[1]);
		return 1;
	}
	tcgetattr(fd, &t);
	cfmakeraw(&t);
	tcsetattr(fd, TCSANOW, &t);
	t0 = now();
	if (mux_open()) {
		printf("CMUX failed\n");
		return 1;
	}
	for (unsigned i = 0; i < sizeof(dlcs) / sizeof(dlcs[0]); i++)
		open_dlc(dlcs[i]);

	if (strcmp(argv[2], "dial")) {
		for (int i = 3; i < argc; i++) {
			int d = atoi(argv[i]);
			char *c = strchr(argv[i], ':');

			if (!c || !opened[d])
				continue;
			ok_seen[d] = err_seen[d] = 0;
			send_at(d, c + 1);
			WAIT(ok_seen[d] || err_seen[d], 5);
		}
		pump(atof(argv[2]));
	} else if (argc == 6) {
		int d = atoi(argv[3]), h = d == 4 ? 2 : 4;
		double end;
		char cmd[64];

		for (int k = 1; k < 64; k++)
			if (opened[k]) {
				ok_seen[k] = err_seen[k] = 0;
				send_at(k, "AT+ECPI=4294967295");
				WAIT(ok_seen[k] || err_seen[k], 2);
			}
		snprintf(cmd, sizeof(cmd), "ATD%s;", argv[4]);
		ok_seen[d] = err_seen[d] = 0;
		last_ecpi = -1;
		send_at(d, cmd);
		end = now() + atof(argv[5]);
		while (now() < end) {
			pump(0.05);
			if (last_ecpi == 2 || last_ecpi == 5 || last_ecpi == 6 ||
			    last_ecpi == 133 || err_seen[d])
				break;
		}
		printf("%8.3f stop: ecpi %d err %d\n", now() - t0, last_ecpi, err_seen[d]);
		frame(d, 0xEF, "\r", 1);	/* abort a pending ATD */
		ok_seen[h] = err_seen[h] = 0;
		send_at(h, "AT+CHUP");
		WAIT(ok_seen[h] || err_seen[h], 3);
		if (!ok_seen[h])
			rc = 3;
		pump(1);
		ok_seen[h] = err_seen[h] = 0;
		send_at(h, "AT+CLCC");
		WAIT(ok_seen[h] || err_seen[h], 3);
		send_at(h, "AT+CEER");
		WAIT(ok_seen[h] > 1 || err_seen[h], 3);
	}
	mux_close();
	close(fd);
	return rc;
}
