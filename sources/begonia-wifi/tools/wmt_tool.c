// SPDX-License-Identifier: GPL-2.0
/*
 * Open replacement for MediaTek's closed wmt_loader / wmt_launcher
 * (MT6785 "soc1_0" CONNSYS). Protocol reconstructed from the BSP kernel
 * driver (common_detect/wmt_detect.c, common_main/linux/wmt_dev.c) and from
 * the stock Android 11 binaries' ioctl sequence.
 *
 *   wmt_tool loader             - /dev/wmtdetect: SoC chip id, module init
 *   wmt_tool launcher [fwdir]   - /dev/stpwmt daemon: config, patch search
 *   wmt_tool pwr on|off         - LPBK power ctrl (func on/off), test only
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

/* /dev/wmtdetect */
#define WD 'w'
#define COMBO_IOCTL_SET_CHIP_ID		_IOW(WD, 1, int)
#define COMBO_IOCTL_GET_SOC_CHIP_ID	_IOR(WD, 3, int)
#define COMBO_IOCTL_DO_MODULE_INIT	_IOR(WD, 4, int)
#define COMBO_IOCTL_GET_ADIE_CHIP_ID	_IOR(WD, 9, int)
#define COMBO_IOCTL_CONNSYS_SOC_HW_INIT	_IOR(WD, 10, int)

/* /dev/stpwmt */
#define WM 0xa0
#define WMT_IOCTL_SET_STP_MODE		_IOW(WM, 5, int)
#define WMT_IOCTL_LPBK_POWER_CTRL	_IOW(WM, 7, int)
#define WMT_IOCTL_GET_CHIP_INFO		_IOR(WM, 12, int)
#define WMT_IOCTL_SET_LAUNCHER_KILL	_IOW(WM, 13, int)
#define WMT_IOCTL_SET_PATCH_NUM		_IOW(WM, 14, int)
#define WMT_IOCTL_SET_PATCH_INFO	_IOW(WM, 15, char *)
#define WMT_IOCTL_WMT_CFG_NAME		_IOWR(WM, 21, char *)
#define WMT_IOCTL_WMT_QUERY_CHIPID	_IOR(WM, 22, int)
#define WMT_IOCTL_WMT_TELL_CHIPID	_IOW(WM, 23, int)
#define WMT_IOCTL_SET_ROM_PATCH_INFO	_IOW(WM, 31, char *)

#define STP_BTIF_FULL	0x3
#define WMT_FM_COMM	0x2

struct wmt_patch_info {		/* WMT_PATCH_INFO, core/include/wmt_lib.h */
	uint32_t seq;
	uint8_t addr[4];
	uint8_t name[256];
};

struct wmt_rom_patch_info {	/* struct wmt_rom_patch_info */
	uint32_t type;
	uint8_t addr[4];
	uint8_t name[256];
};

static const char *fwdir = "/lib/firmware";
static const char *prefix = "soc1_0_";
static int patch_num_set;

static int read_at(const char *path, off_t off, void *buf, size_t len)
{
	int fd = open(path, O_RDONLY), r;

	if (fd < 0)
		return -1;
	r = pread(fd, buf, len, off);
	close(fd);
	return r == (int)len ? 0 : -1;
}

/* For every "<prefix><kind>*_hdr.bin" in fwdir, call fn(dir-relative name). */
static int for_each_patch(const char *kind, int (*fn)(int, const char *), int dev)
{
	char want[64];
	struct dirent *de;
	DIR *d = opendir(fwdir);
	int n = 0;

	if (!d) {
		fprintf(stderr, "opendir %s: %s\n", fwdir, strerror(errno));
		return -1;
	}
	snprintf(want, sizeof(want), "%s%s", prefix, kind);
	while ((de = readdir(d))) {
		size_t l = strlen(de->d_name);

		if (strncmp(de->d_name, want, strlen(want)) || l < 8 ||
		    strcmp(de->d_name + l - 8, "_hdr.bin"))
			continue;
		if (fn(dev, de->d_name) == 0)
			n++;
	}
	closedir(d);
	return n;
}

/* Header: 16 B build time, 4 B platform, u16 hw, u16 sw, then 0x18: info. */
static int set_normal_patch(int dev, const char *name)
{
	char path[512];
	uint8_t info[4];
	struct wmt_patch_info pi = { 0 };

	snprintf(path, sizeof(path), "%s/%s", fwdir, name);
	if (read_at(path, 0x18, info, 4))
		return -1;
	if (!patch_num_set) {
		int num = info[0] >> 4;

		if (ioctl(dev, WMT_IOCTL_SET_PATCH_NUM, num) < 0)
			fprintf(stderr, "SET_PATCH_NUM(%d): %s\n", num, strerror(errno));
		patch_num_set = 1;
	}
	pi.seq = info[0] & 0xf;
	memcpy(pi.addr, info, 4);
	pi.addr[0] = 0;
	strncpy((char *)pi.name, name, sizeof(pi.name) - 1);
	printf("patch %s seq %u addr %02x %02x %02x %02x\n", name, pi.seq,
	       pi.addr[0], pi.addr[1], pi.addr[2], pi.addr[3]);
	if (ioctl(dev, WMT_IOCTL_SET_PATCH_INFO, &pi) < 0) {
		fprintf(stderr, "SET_PATCH_INFO: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

static int set_rom_patch(int dev, const char *name)
{
	char path[512];
	uint8_t info[8];
	struct wmt_rom_patch_info ri = { 0 };

	snprintf(path, sizeof(path), "%s/%s", fwdir, name);
	if (read_at(path, 0x18, info, 8))
		return -1;
	/* stock launcher: skip unless info[3] has high nibble and type <= 5 */
	if (!(info[3] & 0xf0) || info[7] > 5) {
		printf("skip %s (info %02x type %u)\n", name, info[3], info[7]);
		return -1;
	}
	ri.type = info[7];
	memcpy(ri.addr, info, 4);
	ri.addr[0] = 0;
	strncpy((char *)ri.name, name, sizeof(ri.name) - 1);
	printf("rom patch %s type %u addr %02x %02x %02x %02x\n", name, ri.type,
	       ri.addr[0], ri.addr[1], ri.addr[2], ri.addr[3]);
	if (ioctl(dev, WMT_IOCTL_SET_ROM_PATCH_INFO, &ri) < 0) {
		fprintf(stderr, "SET_ROM_PATCH_INFO: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

static int do_loader(void)
{
	int fd = open("/dev/wmtdetect", O_RDWR), chip, adie, r, i;

	if (fd < 0) {
		perror("/dev/wmtdetect");
		return 1;
	}
	/* registers the consys platform driver (mtk_wmt_probe) */
	r = ioctl(fd, COMBO_IOCTL_CONNSYS_SOC_HW_INIT, 0);
	printf("consys hw init: %d\n", r);
	for (i = 0; i < 20; i++) {
		chip = ioctl(fd, COMBO_IOCTL_GET_SOC_CHIP_ID, 0);
		if (chip > 0)
			break;
		usleep(300000);
	}
	printf("soc chip id 0x%x\n", chip);
	if (chip <= 0)
		return 1;
	adie = ioctl(fd, COMBO_IOCTL_GET_ADIE_CHIP_ID, 0);
	printf("adie chip id 0x%x\n", adie);
	r = ioctl(fd, COMBO_IOCTL_SET_CHIP_ID, chip);
	printf("set chip id: %d\n", r);
	r = ioctl(fd, COMBO_IOCTL_DO_MODULE_INIT, chip);
	printf("module init: %d\n", r);
	close(fd);
	return r < 0;
}

/* minimal sd_notify("READY=1") for Type=notify units */
static void notify_ready(void)
{
	const char *path = getenv("NOTIFY_SOCKET");
	struct sockaddr_un sa = { .sun_family = AF_UNIX };
	socklen_t len;
	int fd;

	if (!path || (path[0] != '/' && path[0] != '@') ||
	    strlen(path) >= sizeof(sa.sun_path))
		return;
	strcpy(sa.sun_path, path);
	if (path[0] == '@')
		sa.sun_path[0] = 0;
	len = offsetof(struct sockaddr_un, sun_path) + strlen(path);
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	sendto(fd, "READY=1", 7, 0, (struct sockaddr *)&sa, len);
	close(fd);
}

static int open_stpwmt(void)
{
	int i, fd;

	for (i = 0; i < 50; i++) {
		fd = open("/dev/stpwmt", O_RDWR | O_NOCTTY);
		if (fd >= 0)
			return fd;
		usleep(200000);
	}
	perror("/dev/stpwmt");
	return -1;
}

static int do_launcher(void)
{
	char cfg[256] = "WMT_SOC.cfg", cmd[257];
	int fd = open_stpwmt(), chip, r;
	struct pollfd p;

	if (fd < 0)
		return 1;
	chip = ioctl(fd, WMT_IOCTL_WMT_QUERY_CHIPID, 0);
	printf("chip id from kernel 0x%x\n", chip);
	r = ioctl(fd, WMT_IOCTL_WMT_TELL_CHIPID, chip);
	printf("tell chip id: %d\n", r);
	r = ioctl(fd, WMT_IOCTL_WMT_CFG_NAME, cfg);
	printf("cfg name %s: %d\n", cfg, r);
	r = ioctl(fd, WMT_IOCTL_SET_STP_MODE, STP_BTIF_FULL | (WMT_FM_COMM << 4));
	printf("stp mode: %d\n", r);
	r = ioctl(fd, WMT_IOCTL_SET_LAUNCHER_KILL, 0);
	fflush(stdout);
	notify_ready();

	p.fd = fd;
	p.events = POLLIN;
	for (;;) {
		const char *resp = "ok";

		r = poll(&p, 1, -1);
		if (r < 0) {
			if (errno == EINTR)
				continue;
			perror("poll");
			break;
		}
		if (!(p.revents & POLLIN))
			continue;
		r = read(fd, cmd, sizeof(cmd) - 1);
		if (r <= 0)
			continue;
		cmd[r] = 0;
		printf("cmd: %s\n", cmd);
		if (!strcmp(cmd, "srh_patch")) {
			if (for_each_patch("patch_", set_normal_patch, fd) <= 0)
				resp = "fail";
		} else if (!strcmp(cmd, "srh_rom_patch")) {
			if (for_each_patch("ram_", set_rom_patch, fd) <= 0)
				resp = "fail";
		} else if (!strcmp(cmd, "update_patch_version")) {
			/* stock only refreshes Android properties */
		} else {
			printf("unhandled cmd, answering ok\n");
		}
		if (write(fd, resp, strlen(resp)) < 0)
			perror("write resp");
		printf("resp: %s\n", resp);
		fflush(stdout);
	}
	close(fd);
	return 0;
}

static int do_pwr(const char *arg)
{
	int fd = open_stpwmt(), r, on = !strcmp(arg, "on");

	if (fd < 0)
		return 1;
	/* 2: func_on(LPBK) unconditionally, 3: func_off(LPBK) */
	r = ioctl(fd, WMT_IOCTL_LPBK_POWER_CTRL, on ? 2 : 3);
	printf("power %s: %d (%s)\n", on ? "on" : "off", r, r ? strerror(errno) : "ok");
	if (on && !r) {
		printf("chip 0x%x hw 0x%x fw 0x%x ip 0x%x\n",
		       ioctl(fd, WMT_IOCTL_GET_CHIP_INFO, 0),
		       ioctl(fd, WMT_IOCTL_GET_CHIP_INFO, 1),
		       ioctl(fd, WMT_IOCTL_GET_CHIP_INFO, 2),
		       ioctl(fd, WMT_IOCTL_GET_CHIP_INFO, 3));
	}
	close(fd);
	return r != 0;
}

/* /dev/wmtWifi (wmt_chrdev_wifi): "WR-BUF:NVRAM"+data in one write, "1"/"0" */
static int do_wifi_nvram(const char *file)
{
	static char buf[12 + 8192];
	int in = open(file, O_RDONLY), fd, n, r;

	if (in < 0) {
		perror(file);
		return 1;
	}
	memcpy(buf, "WR-BUF:NVRAM", 12);
	n = read(in, buf + 12, sizeof(buf) - 12);
	close(in);
	if (n <= 0)
		return 1;
	fd = open("/dev/wmtWifi", O_WRONLY);
	if (fd < 0) {
		perror("/dev/wmtWifi");
		return 1;
	}
	r = write(fd, buf, 12 + n);
	printf("nvram %d bytes: %d (%s)\n", n, r, r < 0 ? strerror(errno) : "ok");
	close(fd);
	return r < 0;
}

static int do_wifi(const char *arg)
{
	int fd = open("/dev/wmtWifi", O_WRONLY), r;
	const char *v = !strcmp(arg, "on") ? "1" : "0";

	if (fd < 0) {
		perror("/dev/wmtWifi");
		return 1;
	}
	r = write(fd, v, 1);
	printf("wifi %s: %d (%s)\n", arg, r, r < 0 ? strerror(errno) : "ok");
	close(fd);
	return r < 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc >= 2 && !strcmp(argv[1], "loader"))
		return do_loader();
	if (argc >= 2 && !strcmp(argv[1], "launcher")) {
		if (argc >= 3)
			fwdir = argv[2];
		return do_launcher();
	}
	if (argc >= 3 && !strcmp(argv[1], "pwr"))
		return do_pwr(argv[2]);
	if (argc >= 3 && !strcmp(argv[1], "wifi-nvram"))
		return do_wifi_nvram(argv[2]);
	if (argc >= 3 && !strcmp(argv[1], "wifi"))
		return do_wifi(argv[2]);
	fprintf(stderr, "usage: %s loader | launcher [fwdir] | pwr on|off | wifi-nvram FILE | wifi on|off\n", argv[0]);
	return 2;
}
