// SPDX-License-Identifier: GPL-2.0
/*
 * begonia: minimal open replacement for MTK ccci_mdinit (test stage).
 * The kernel only accepts CCCI_IOC_DO_START_MD from a process named
 * "ccci_mdinit", and stops the modem when /dev/ccci_monitor (FSM monitor)
 * is closed.
 *
 *   ccci_mdinit [seconds]   start MD1, print status messages, stop on exit
 *
 * seconds = 0: run until killed (service mode).  Tells systemd READY=1 when
 * the modem is READY (Type=notify), exits with status 3 if the modem goes to
 * EXCEPTION, so that the service manager can restart it.
 */
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <stddef.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CCCI_IOC_MAGIC 'C'
#define CCCI_IOC_GET_MD_STATE	_IOR(CCCI_IOC_MAGIC, 1, unsigned int)
#define CCCI_IOC_FORCE_MD_ASSERT	_IO(CCCI_IOC_MAGIC, 4)
#define CCCI_IOC_DO_START_MD	_IO(CCCI_IOC_MAGIC, 13)
#define CCCI_IOC_SET_BOOT_DATA	_IOW(CCCI_IOC_MAGIC, 47, unsigned int[16])

struct ccci_header { uint32_t data[2]; uint16_t channel:16; uint16_t seq:15;
		     uint16_t assert_bit:1; uint32_t reserved; };

static const char *msg_name(uint32_t m)
{
	static const char *n[] = { "FORCE_STOP_REQUEST", "FLIGHT_STOP_REQUEST",
		"FORCE_START_REQUEST", "FLIGHT_START_REQUEST", "RESET_REQUEST",
		"EXCEPTION", "SEND_BATTERY_INFO", "STORE_NVRAM_MD_TYPE",
		"CFG_UPDATE", "RANDOM_PATTERN" };
	if (m >= 0xFAF50001 && m <= 0xFAF5000A)
		return n[m - 0xFAF50001];
	return "?";
}

static double now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

static void sd_notify_ready(void)
{
	const char *e = getenv("NOTIFY_SOCKET");
	struct sockaddr_un sa = { .sun_family = AF_UNIX };
	int s;

	if (!e || (e[0] != '/' && e[0] != '@') || strlen(e) >= sizeof(sa.sun_path))
		return;
	strcpy(sa.sun_path, e);
	if (e[0] == '@')
		sa.sun_path[0] = 0;
	s = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (s < 0)
		return;
	sendto(s, "READY=1", 7, 0, (struct sockaddr *)&sa,
	       offsetof(struct sockaddr_un, sun_path) + strlen(e));
	close(s);
}

int main(int argc, char **argv)
{
	static const char *st[] = { "INVALID", "BOOTING", "READY", "EXCEPTION" };
	unsigned int boot_data[16] = { 0 };
	int secs = argc > 1 ? atoi(argv[1]) : 30;
	/* optional: force an MD assert after this many seconds (debug) */
	int assert_at = argc > 2 ? atoi(argv[2]) : 0;
	int asserted = 0;
	unsigned int state, last = 99;
	double t0 = now();
	pid_t reader;
	int fd;

	fd = open("/dev/ccci_monitor", O_RDWR);
	if (fd < 0) {
		perror("open /dev/ccci_monitor");
		return 1;
	}
	/* mdlog mode 0 (idle), SBP 0 (default), dump flag: keep */
	boot_data[2] = 0xFFFFFFFF;
	if (ioctl(fd, CCCI_IOC_SET_BOOT_DATA, boot_data))
		perror("SET_BOOT_DATA");
	reader = fork();
	if (reader == 0) {
		unsigned char buf[64];
		ssize_t n;

		while ((n = read(fd, buf, sizeof(buf))) > 0) {
			struct ccci_header *h = (void *)buf;

			printf("[%7.3f] msg 0x%08x %s (resv 0x%x)\n", now() - t0,
			       h->data[1], msg_name(h->data[1]), h->reserved);
			fflush(stdout);
		}
		_exit(0);
	}
	printf("[%7.3f] DO_START_MD: %d\n", now() - t0,
	       ioctl(fd, CCCI_IOC_DO_START_MD) ? -errno : 0);
	fflush(stdout);
	while (!secs || now() - t0 < secs) {
		if (!ioctl(fd, CCCI_IOC_GET_MD_STATE, &state) && state != last) {
			printf("[%7.3f] state %s\n", now() - t0,
			       state < 4 ? st[state] : "?");
			fflush(stdout);
			last = state;
			if (state == 2)
				sd_notify_ready();
			if (state == 3 && !secs) {
				sleep(3);	/* let the kernel finish the dump */
				kill(reader, SIGKILL);
				waitpid(reader, NULL, 0);
				printf("[%7.3f] modem exception, exiting\n", now() - t0);
				close(fd);
				return 3;
			}
		}
		if (assert_at && !asserted && now() - t0 >= assert_at) {
			printf("[%7.3f] FORCE_MD_ASSERT: %d\n", now() - t0,
			       ioctl(fd, CCCI_IOC_FORCE_MD_ASSERT) ? -errno : 0);
			fflush(stdout);
			asserted = 1;
		}
		usleep(50000);
	}
	kill(reader, SIGKILL);
	waitpid(reader, NULL, 0);
	printf("[%7.3f] closing (kernel stops MD)\n", now() - t0);
	close(fd);
	return 0;
}
