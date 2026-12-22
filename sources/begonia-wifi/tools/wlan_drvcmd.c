// SPDX-License-Identifier: GPL-2.0
/*
 * wlan_drvcmd - send a gen4m "driver command" (the Android private ioctl,
 * SIOCDEVPRIVATE+1) to wlan0 and print the reply, e.g.
 *   wlan_drvcmd "SETSUSPENDMODE 1"
 * Android's Wi-Fi HAL sends SETSUSPENDMODE 1/0 on screen off/on: the firmware
 * then filters broadcast/multicast so they no longer interrupt (and wake) the host.
 * usage: wlan_drvcmd [-i ifname] "COMMAND args"
 */
#include <net/if.h>
#include <linux/sockios.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

struct priv_driver_cmd_s {	/* gen4m os/linux/gl_wext_priv.c */
	char buf[512];
	int used_len;
	int total_len;
};

int main(int argc, char **argv)
{
	const char *ifn = "wlan0";
	struct priv_driver_cmd_s c = { .total_len = sizeof(c.buf) };
	struct ifreq ifr = { 0 };
	int s, r;

	if (argc > 2 && !strcmp(argv[1], "-i")) {
		ifn = argv[2];
		argv += 2;
		argc -= 2;
	}
	if (argc != 2) {
		fprintf(stderr, "usage: wlan_drvcmd [-i ifname] \"COMMAND args\"\n");
		return 2;
	}
	snprintf(c.buf, sizeof(c.buf), "%s", argv[1]);
	c.used_len = strlen(c.buf) + 1;
	snprintf(ifr.ifr_name, IFNAMSIZ, "%s", ifn);
	ifr.ifr_data = (void *)&c;
	s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s < 0) {
		perror("socket");
		return 1;
	}
	r = ioctl(s, SIOCDEVPRIVATE + 1, &ifr);
	if (r < 0) {
		perror("ioctl");
		return 1;
	}
	if (c.buf[0])
		printf("%s\n", c.buf);
	close(s);
	return 0;
}
