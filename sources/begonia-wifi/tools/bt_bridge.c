// SPDX-License-Identifier: GPL-2.0
/*
 * bt_bridge - connect the MTK CONNSYS Bluetooth char device (/dev/stpbt,
 * H4 byte stream) to BlueZ through the kernel's virtual HCI (/dev/vhci).
 *
 * Before the HCI device is registered the controller gets its public
 * address from the stock NVRAM file (BT_Addr, first 6 bytes, MSB first)
 * with the MediaTek vendor command 0xfc1a, as the stock stack does.
 * It also gets the sleep parameters (NVRAM bytes 18..24, vendor command
 * 0xfc7a "Set Sleep Timeout", as GORMcmd_HCC_Set_Sleep_Timeout in the stock
 * libbluetooth_mtk.so): without them the BT firmware never sleeps and keeps
 * CONNSYS (and the SoC 26 MHz clock, DRAM) awake all the time.
 * Like the stock init it then sets the voice setting (HCI 0x0c26 from
 * NVRAM bytes 6..7, GORMcmd_HCC_Set_Voice) and the PCM interface (vendor
 * command 0xfc72 from NVRAM bytes 8..11, GORMcmd_HCC_Set_PCM): SCO audio
 * goes through the CONNSYS SRAM (mtk-btcvsd-snd), not over HCI.
 *
 * SCO audio: see sco_bridge.c (BTCVSD).
 *
 * usage: bt_bridge [BT_Addr file]
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "sco_bridge.h"

#define STPBT "/dev/stpbt"
#define VHCI "/dev/vhci"
#define MAXF (4 + 65535)

static volatile sig_atomic_t stop;
static pthread_mutex_t vhci_lock = PTHREAD_MUTEX_INITIALIZER;
static void on_sig(int s) { (void)s; stop = 1; }

static void notify_ready(void)
{
	const char *p = getenv("NOTIFY_SOCKET");
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	int fd;

	if (!p || !*p || strlen(p) >= sizeof(a.sun_path))
		return;
	strcpy(a.sun_path, p);
	if (a.sun_path[0] == '@')
		a.sun_path[0] = 0;
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	sendto(fd, "READY=1", 7, 0, (struct sockaddr *)&a,
	       offsetof(struct sockaddr_un, sun_path) + strlen(p));
	close(fd);
}

/* H4 reassembly of the stpbt byte stream */
static uint8_t rb[MAXF];
static size_t rlen;

/* length of the complete frame at rb, 0 if incomplete, -1 if garbage */
static long frame_len(void)
{
	size_t hl, pl;

	if (!rlen)
		return 0;
	switch (rb[0]) {
	case 0x04: hl = 3; if (rlen < hl) return 0; pl = rb[2]; break;
	case 0x02: hl = 5; if (rlen < hl) return 0; pl = rb[3] | rb[4] << 8; break;
	case 0x03: hl = 4; if (rlen < hl) return 0; pl = rb[3]; break;
	case 0x05: hl = 5; if (rlen < hl) return 0; pl = (rb[3] | rb[4] << 8) & 0x3fff; break;
	default: return -1;
	}
	return rlen >= hl + pl ? (long)(hl + pl) : 0;
}

/* read from stpbt and hand complete frames to cb; returns <0 on error */
static int pump_stpbt(int fd, int (*cb)(const uint8_t *, size_t, void *), void *ctx)
{
	/* the driver's buffer is 2048 bytes; asking for more only logs a warning */
	size_t want = sizeof(rb) - rlen;
	ssize_t n = read(fd, rb + rlen, want > 2048 ? 2048 : want);
	long fl;

	if (n < 0)
		return errno == EAGAIN || errno == EINTR ? 0 : -errno;
	if (n == 0)
		return -EIO;
	rlen += n;
	while ((fl = frame_len()) != 0) {
		if (fl < 0) {
			fprintf(stderr, "bt_bridge: dropping byte 0x%02x\n", rb[0]);
			memmove(rb, rb + 1, --rlen);
			continue;
		}
		int r = cb(rb, fl, ctx);
		memmove(rb, rb + fl, rlen - fl);
		rlen -= fl;
		if (r)
			return r;
	}
	return 0;
}

static int write_all(int fd, const uint8_t *b, size_t n)
{
	int tries = 0;

	while (n) {
		ssize_t w = write(fd, b, n);

		if (w < 0 && (errno == EAGAIN || errno == EINTR) && tries++ < 50) {
			struct timespec ts = { 0, 10 * 1000 * 1000 };
			nanosleep(&ts, NULL);
			continue;
		}
		if (w <= 0)
			return -1;
		b += w;
		n -= w;
	}
	return 0;
}

struct wait_cc { uint16_t op; int done; uint8_t status; };

static int cc_cb(const uint8_t *f, size_t n, void *ctx)
{
	struct wait_cc *w = ctx;

	if (n >= 7 && f[0] == 0x04 && f[1] == 0x0e && (f[4] | f[5] << 8) == w->op) {
		w->done = 1;
		w->status = f[6];
		return 1;
	}
	if (n >= 7 && f[0] == 0x04 && f[1] == 0x0f && (f[5] | f[6] << 8) == w->op && f[3]) {
		w->done = 1;
		w->status = f[3];
		return 1;
	}
	fprintf(stderr, "bt_bridge: early frame type %02x len %zu ignored\n", f[0], n);
	return 0;
}

static int hci_cmd(int fd, uint16_t op, const uint8_t *p, uint8_t plen)
{
	uint8_t c[260] = { 0x01, op & 0xff, op >> 8, plen };
	struct wait_cc w = { .op = op };
	struct pollfd pfd = { .fd = fd, .events = POLLIN };

	memcpy(c + 4, p, plen);
	if (write_all(fd, c, 4 + plen))
		return -1;
	while (!w.done) {
		int r = poll(&pfd, 1, 3000);

		if (r <= 0)
			return -2;
		r = pump_stpbt(fd, cc_cb, &w);
		if (r < 0)
			return -3;
	}
	return w.status;
}

/*
 * The controller sets "Synchronization Train" in LMP features page 2 but
 * answers Read Synchronization Train Parameters (0x0c77) with Unknown
 * Command, which aborts the kernel's HCI init: hide the feature.
 *
 * Its Supported Commands bitmap also has octets 25-28 (the Bluetooth 4.0
 * LE command set) all zero although LE scanning, advertising and
 * connections work; the kernel then leaves LE Advertising Report and LE
 * Connection Complete out of the LE event mask. Declare the 4.0 LE set.
 */
static void fixup_event(uint8_t *f, size_t n)
{
	if (n >= 17 && f[0] == 0x04 && f[1] == 0x0e && f[4] == 0x04 && f[5] == 0x10 &&
	    f[6] == 0 && f[7] == 2)
		f[9] &= ~0x04;	/* LMP_SYNC_TRAIN */
	if (n >= 71 && f[0] == 0x04 && f[1] == 0x0e && f[4] == 0x02 && f[5] == 0x10 &&
	    f[6] == 0) {
		uint8_t *cmds = f + 7;

		cmds[25] |= 0xf7;	/* LE Set Event Mask ... LE Set Adv Data */
		cmds[26] |= 0xff;	/* LE Set Scan Rsp Data ... LE Clear FAL */
		cmds[27] |= 0xff;	/* LE Add to FAL ... LE Rand */
		cmds[28] |= 0x7f;	/* LE Start Encryption ... LE Test End */
	}
}

static int to_vhci(const uint8_t *f, size_t n, void *ctx)
{
	int r;

	fixup_event((uint8_t *)f, n);
	sco_event(f, n);
	pthread_mutex_lock(&vhci_lock);
	r = write_all(*(int *)ctx, f, n);
	pthread_mutex_unlock(&vhci_lock);
	if (r) {
		/*
		 * hci0 is down (bluetoothd powered it off): the core refuses
		 * frames with ENXIO.  Late events (the reply to the last
		 * command) are dropped; the bridge keeps hci0 for power on.
		 */
		if (errno == ENXIO) {
			fprintf(stderr, "bt_bridge: hci down, dropped event 0x%02x\n",
				n > 1 ? f[1] : 0);
			return 0;
		}
		fprintf(stderr, "bt_bridge: vhci write: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	uint8_t nv[25], la[6], buf[MAXF];
	const uint8_t *addr = nv;
	int bt, vh, r, have_addr = 0, have_sleep = 0;
	struct sigaction sa = { .sa_handler = on_sig };

	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	signal(SIGPIPE, SIG_IGN);

	if (argc > 1) {
		FILE *f = fopen(argv[1], "rb");

		size_t n = f ? fread(nv, 1, sizeof(nv), f) : 0;

		have_addr = n >= 6;
		have_sleep = n >= 25;
		if (!have_addr)
			fprintf(stderr, "bt_bridge: cannot read address from %s\n", argv[1]);
		if (f)
			fclose(f);
	}

	bt = open(STPBT, O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (bt < 0) {
		perror(STPBT);
		return 1;
	}

	if (have_addr) {
		for (int i = 0; i < 6; i++)
			la[i] = addr[5 - i];
		r = hci_cmd(bt, 0xfc1a, la, 6);
		fprintf(stderr, "bt_bridge: set address %02X:%02X:%02X:%02X:%02X:%02X -> %d\n",
			addr[0], addr[1], addr[2], addr[3], addr[4], addr[5], r);
	}
	if (have_sleep) {
		r = hci_cmd(bt, 0xfc7a, nv + 18, 7);
		fprintf(stderr, "bt_bridge: set sleep %02x %02x %02x %02x %02x %02x %02x -> %d\n",
			nv[18], nv[19], nv[20], nv[21], nv[22], nv[23], nv[24], r);
	}

	if (have_sleep) {	/* n >= 25 covers bytes 6..11 too */
		r = hci_cmd(bt, 0x0c26, nv + 6, 2);
		fprintf(stderr, "bt_bridge: set voice %02x %02x -> %d\n", nv[6], nv[7], r);
		r = hci_cmd(bt, 0xfc72, nv + 8, 4);
		fprintf(stderr, "bt_bridge: set pcm %02x %02x %02x %02x -> %d\n",
			nv[8], nv[9], nv[10], nv[11], r);
	}

	vh = open(VHCI, O_RDWR | O_CLOEXEC);
	if (vh < 0) {
		perror(VHCI);
		return 1;
	}
	/* create a primary controller */
	if (write_all(vh, (const uint8_t[]){ 0xff, 0x00 }, 2)) {
		perror("vhci create");
		return 1;
	}
	r = read(vh, buf, sizeof(buf));
	if (r == 4 && buf[0] == 0xff)
		fprintf(stderr, "bt_bridge: hci%d registered\n", buf[2] | buf[3] << 8);
	else
		fprintf(stderr, "bt_bridge: unexpected vhci reply len %d\n", r);

	sco_init(vh, &vhci_lock);
	notify_ready();

	struct pollfd p[2] = { { .fd = bt, .events = POLLIN }, { .fd = vh, .events = POLLIN } };

	while (!stop) {
		r = poll(p, 2, -1);
		if (r < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (p[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			fprintf(stderr, "bt_bridge: stpbt hangup\n");
			break;
		}
		if (p[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			fprintf(stderr, "bt_bridge: vhci hangup\n");
			break;
		}
		if (p[0].revents & POLLIN) {
			r = pump_stpbt(bt, to_vhci, &vh);
			if (r < 0) {
				fprintf(stderr, "bt_bridge: stpbt read/forward failed: %s\n",
					r == -1 ? "vhci write" : strerror(-r));
				break;
			}
		}
		if (p[1].revents & POLLIN) {
			ssize_t n = read(vh, buf, sizeof(buf));

			if (n > 0 && sco_host_packet(buf, n))
				continue;
			if (n > 0 && write_all(bt, buf, n))
				fprintf(stderr, "bt_bridge: stpbt write failed (type %02x len %zd): %s\n",
					buf[0], n, strerror(errno));
			else if (n < 0 && errno != EINTR && errno != EAGAIN)
				break;
		}
	}
	close(vh);
	close(bt);
	return stop ? 0 : 1;
}
