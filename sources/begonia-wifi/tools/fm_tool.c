// SPDX-License-Identifier: GPL-2.0
/*
 * fm_tool: drive the MediaTek MT6631 FM receiver (/dev/fm of fmradio_drv)
 * on begonia. The driver powers FM down when /dev/fm is closed, so every
 * command runs while this process keeps it open.
 *
 *   fm_tool play <MHz> [seconds]   power up, tune, stay on (Ctrl-C to stop)
 *   fm_tool scan                   list stations (frequency, RSSI)
 *   fm_tool info <MHz>             tune, print RSSI/stereo, power down
 *   fm_tool raw <MHz> <seconds>    print raw RDS groups (blocks A-D, CRC flags,
 *                                  corrected bit counts), for diagnostics
 *   fm_tool daemon <MHz>           for a program (the FM radio app): commands
 *                                  on stdin, state on stdout, one per line
 * Frequencies in MHz (87.5-108.0). Interface: the ioctls of fm_ioctl.h.
 *
 * daemon protocol (frequencies in 10 kHz units, as the driver):
 *   in:  tune <f>   scan   mono <1 forced|0 auto>   blocks   quit
 *   out: on <chip>   freq <f>   sig <rssi> <stereo 0|1>   ps <name>
 *        rt <radio text>   found <f> <dBm>   scanned <count>   err <text>
 *        blocks <good> <bad> (RDS block counters)
 *        groups <total> <type>:<count>... (RDS groups seen, e.g. 0A:120 2A:40;
 *        2A/2B carry the radio text: none = the station sends no text)
 *        pty <code> (RDS programme type, 0 = none)
 *
 * The radio text is decoded here from the raw groups, not taken from the
 * driver: the chip corrects damaged blocks, the corrections are often wrong,
 * and the driver's text assembly keeps them. On the stations tried it never
 * finished a text (29.12.2026). Here a segment counts when its blocks needed
 * no correction or came twice the same, and a text is printed when all of
 * its segments came since the previous one.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct fm_tune_parm {
	unsigned char err, band, space, hilo, deemphasis;
	unsigned short freq;	/* 10 kHz units */
};
#define FM_IOC_MAGIC 0xf5
#define FM_IOCTL_POWERUP	_IOWR(FM_IOC_MAGIC, 0, struct fm_tune_parm *)
#define FM_IOCTL_POWERDOWN	_IOWR(FM_IOC_MAGIC, 1, int32_t *)
#define FM_IOCTL_TUNE		_IOWR(FM_IOC_MAGIC, 2, struct fm_tune_parm *)
#define FM_IOCTL_SETVOL		_IOWR(FM_IOC_MAGIC, 4, uint32_t *)
#define FM_IOCTL_MUTE		_IOWR(FM_IOC_MAGIC, 6, uint32_t *)
#define FM_IOCTL_GETRSSI	_IOWR(FM_IOC_MAGIC, 7, int32_t *)
#define FM_IOCTL_GETCHIPID	_IOWR(FM_IOC_MAGIC, 10, uint16_t *)
#define FM_IOCTL_GETMONOSTERO	_IOWR(FM_IOC_MAGIC, 13, uint16_t *)
#define FM_IOCTL_SETMONOSTERO	_IOWR(FM_IOC_MAGIC, 37, int32_t)
#define FM_IOCTL_GETGOODBCNT	_IOWR(FM_IOC_MAGIC, 15, uint16_t *)
#define FM_IOCTL_GETBADBNT	_IOWR(FM_IOC_MAGIC, 16, uint16_t *)
#define FM_IOCTL_ANA_SWITCH	_IOWR(FM_IOC_MAGIC, 30, int32_t *)
struct fm_softmute_tune_t {
	int32_t rssi;
	unsigned short freq;
	int32_t valid;
};
#define FM_IOCTL_SOFT_MUTE_TUNE	_IOWR(FM_IOC_MAGIC, 63, struct fm_softmute_tune_t *)
#define FM_IOCTL_RDS_ONOFF	_IOWR(FM_IOC_MAGIC, 18, uint16_t *)
#define FM_IOCTL_PRE_SEARCH	_IOWR(FM_IOC_MAGIC, 45, int32_t)
#define FM_IOCTL_RESTORE_SEARCH	_IOWR(FM_IOC_MAGIC, 46, int32_t)

/* raw RDS: the driver keeps the last chunk of groups the chip delivered */
struct rds_packet_t {
	unsigned short blkA, blkB, blkC, blkD, cbc, crc;
};
struct rds_raw_t {
	int32_t dirty, len;
	unsigned char data[148];	/* struct rds_rx_t: sin, cos, 12 packets */
};
#define FM_IOCTL_RDS_GET_LOG	_IOWR(FM_IOC_MAGIC, 35, struct rds_raw_t *)

/* RDS state returned by read(): struct rds_t of fm_rds.h (same aarch64 ABI) */
struct rds_ct_t {
	unsigned short Month, Day, Year, Hour, Minute;
	unsigned char Local_Time_offset_signbit, Local_Time_offset_half_hour;
};
struct rds_flag_t {
	unsigned char TP, TA, Music, Stereo, Artificial_Head, Compressed,
		Dynamic_PTY, Text_AB;
	unsigned int flag_status;
};
struct rds_af_t {
	signed short AF_Num;
	signed short AF[2][25];
	unsigned char Addr_Cnt, isMethod_A, isAFNum_Get;
};
struct rds_ps_t {
	unsigned char PS[4][8];
	unsigned char Addr_Cnt;
};
struct rds_rt_t {
	unsigned char TextData[4][64];
	unsigned char GetLength, isRTDisplay, TextLength, isTypeA, BufCnt;
	unsigned short Addr_Cnt;
};
struct rds_group_cnt_t {
	unsigned int total, groupA[16], groupB[16];
};
struct rds_t {
	struct rds_ct_t CT;
	struct rds_flag_t RDSFlag;
	unsigned short PI;
	unsigned char Switch_TP, PTY;
	struct rds_af_t AF_Data, AFON_Data;
	unsigned char Radio_Page_Code;
	unsigned short Program_Item_Number_Code;
	unsigned char Extend_Country_Code;
	unsigned short Language_Code;
	struct rds_ps_t PS_Data;
	unsigned char PS_ON[8];
	struct rds_rt_t RT_Data;
	unsigned short event_status;
	struct rds_group_cnt_t gc;
};
#define RDS_EVENT_PROGRAMNAME		0x0008
#define RDS_EVENT_LAST_RADIOTEXT	0x0040

#define BAND_UE 1
#define SPACE_100K 1

static int fd = -1;
static volatile sig_atomic_t stop;
static int retuned;	/* daemon: forget the RDS of the old station */
static struct rds_group_cnt_t gcnt;	/* daemon: group counters of the last read */

static void on_signal(int s) { (void)s; stop = 1; }

static unsigned short mhz(const char *s)
{
	double f = atof(s);

	if (f < 87.5 || f > 108.0) {
		fprintf(stderr, "frequency %s out of 87.5-108.0 MHz\n", s);
		exit(2);
	}
	return (unsigned short)(f * 100 + 0.5);
}

static int xioctl(unsigned long req, void *arg, const char *what)
{
	int r = ioctl(fd, req, arg);

	if (r < 0)
		fprintf(stderr, "%s: %s\n", what, strerror(errno));
	return r;
}

static void status(unsigned short f)
{
	int32_t rssi = 0;
	uint16_t st = 0;

	xioctl(FM_IOCTL_GETRSSI, &rssi, "GETRSSI");
	xioctl(FM_IOCTL_GETMONOSTERO, &st, "GETMONOSTERO");
	printf("%.1f MHz  rssi %d  %s\n", f / 100.0, rssi, st ? "stereo" : "mono");
	fflush(stdout);
}

static int powerup(unsigned short f)
{
	struct fm_tune_parm p = { .band = BAND_UE, .space = SPACE_100K, .freq = f };
	uint16_t id = 0;
	uint32_t vol = 15;

	if (xioctl(FM_IOCTL_POWERUP, &p, "POWERUP") < 0)
		return -1;
	xioctl(FM_IOCTL_GETCHIPID, &id, "GETCHIPID");
	xioctl(FM_IOCTL_SETVOL, &vol, "SETVOL");
	fprintf(stderr, "FM on, chip 0x%04x\n", id);
	return 0;
}

static void powerdown(void)
{
	int32_t type = 0;

	xioctl(FM_IOCTL_POWERDOWN, &type, "POWERDOWN");
}

/* as the Android FM service: a soft-mute tune on every 100 kHz channel;
 * out(f, rssi) for each station, returns their number */
static int scan_band(void (*out)(unsigned short, int))
{
	unsigned short f;
	int n = 0;

	for (f = 8750; f <= 10800 && !stop; f += 10) {
		struct fm_softmute_tune_t t = { .freq = f };

		if (xioctl(FM_IOCTL_SOFT_MUTE_TUNE, &t, "SOFT_MUTE_TUNE") < 0)
			break;
		if (t.valid) {
			out(f, (t.rssi * 6) >> 4);	/* chip units -> dBm, as GETRSSI does */
			n++;
		}
	}
	return n;
}

static void scan_print(unsigned short f, int rssi)
{
	printf("%.1f MHz  %d dBm\n", f / 100.0, rssi);
	fflush(stdout);
}

static void scan_found(unsigned short f, int rssi)
{
	printf("found %u %d\n", f, rssi);
	fflush(stdout);
}

/*
 * RDS strings as UTF-8, trailing blanks cut.  Printable ASCII is kept; bytes
 * 0xC0-0xFF, 0xA8 and 0xB8 are taken as Windows-1251 Cyrillic (what Russian
 * stations send in practice, outside the RDS code table); anything else
 * becomes a blank.
 */
static void put_text(const char *tag, const unsigned char *p, int len)
{
	char b[200];
	int i, n = 0;

	if (len > 64)
		len = 64;
	for (i = 0; i < len && p[i]; i++) {
		unsigned c = p[i], u = 0;

		if (c >= 0x20 && c < 0x7f) {
			b[n++] = c;
			continue;
		}
		if (c >= 0xc0)
			u = 0x410 + (c - 0xc0);		/* А..я */
		else if (c == 0xa8)
			u = 0x401;			/* Ё */
		else if (c == 0xb8)
			u = 0x451;			/* ё */
		if (u) {
			b[n++] = 0xc0 | (u >> 6);
			b[n++] = 0x80 | (u & 0x3f);
		} else {
			b[n++] = ' ';
		}
	}
	while (n > 0 && b[n - 1] == ' ')
		n--;
	b[n] = 0;
	printf("%s %s\n", tag, b);
	fflush(stdout);
}

static int tune(unsigned short f)
{
	struct fm_tune_parm p = { .band = BAND_UE, .space = SPACE_100K, .freq = f };

	if (xioctl(FM_IOCTL_TUNE, &p, "TUNE") < 0) {
		printf("err tune %u\n", f);
		fflush(stdout);
		return -1;
	}
	printf("freq %u\nps \nrt \n", f);
	retuned = 1;
	fflush(stdout);
	return 0;
}

/* raw RDS groups -> radio text and programme type (see the top comment) */
static struct {
	unsigned short pi, pi_cand;
	int pi_cnt;
	int ver, ab;			/* 2A/2B, text A/B flag; -1 unknown */
	unsigned char cand[64], conf[64], last[64];
	unsigned int have, filled;	/* segments: a candidate / confirmed since the last text */
	int lastlen;
	int pty, pty_cand, pty_cnt;
} rt;

static void rt_clear(void)
{
	memset(rt.conf, ' ', sizeof(rt.conf));
	rt.have = rt.filled = 0;
}

static void rt_reset(void)
{
	memset(&rt, 0, sizeof(rt));
	rt.ver = rt.ab = rt.pty = -1;
	rt_clear();
}

static void rds_feed(const struct rds_packet_t *p)
{
	unsigned int crc = p->crc, cbc = p->cbc, mask;
	int nA = cbc >> 12 & 15, nB = cbc >> 8 & 15, nC = cbc >> 4 & 15, nD = cbc & 15;
	int typ, ver, seg, ab, w, clean, i, end = -1, len;
	unsigned char t[4];

	/* the station: three times the same PI from blocks A that needed no correction */
	if ((crc & 8) && !nA) {
		if (p->blkA == rt.pi_cand) {
			if (rt.pi_cnt < 3)
				rt.pi_cnt++;
		} else {
			rt.pi_cand = p->blkA;
			rt.pi_cnt = 1;
		}
		if (rt.pi_cnt >= 3 && rt.pi != rt.pi_cand) {
			rt_reset();	/* another station (a chunk of the old one after a tune) */
			rt.pi = rt.pi_cand = p->blkA;
			rt.pi_cnt = 3;
		}
	}
	if (!rt.pi || !(crc & 8) || p->blkA != rt.pi || !(crc & 4))
		return;			/* not this station, or no block B */
	if (!nB) {			/* programme type: in every group, three times the same */
		int pty = p->blkB >> 5 & 31;

		if (pty == rt.pty_cand) {
			if (rt.pty_cnt < 3 && ++rt.pty_cnt == 3 && pty != rt.pty) {
				rt.pty = pty;
				printf("pty %d\n", pty);
			}
		} else {
			rt.pty_cand = pty;
			rt.pty_cnt = 1;
		}
	}
	typ = p->blkB >> 12;
	ver = p->blkB >> 11 & 1;
	if (typ != 2 || (ver ? !(crc & 1) : (crc & 3) != 3))
		return;			/* not radio text, or its text blocks are bad */
	seg = p->blkB & 15;
	ab = p->blkB >> 4 & 1;
	clean = !nB && !nD && (ver || !nC);
	if (ver != rt.ver || ab != rt.ab) {
		if (rt.ab >= 0 && !clean)
			return;		/* a new text announced by a corrected block: wait */
		rt.ver = ver;
		rt.ab = ab;
		rt_clear();
	}
	w = ver ? 2 : 4;
	t[0] = (ver ? p->blkD : p->blkC) >> 8;
	t[1] = (ver ? p->blkD : p->blkC) & 0xff;
	t[2] = p->blkD >> 8;
	t[3] = p->blkD & 0xff;
	if (!clean && !((rt.have >> seg & 1) && !memcmp(rt.cand + seg * w, t, w))) {
		memcpy(rt.cand + seg * w, t, w);	/* corrected: wait for the same again */
		rt.have |= 1u << seg;
		return;
	}
	memcpy(rt.cand + seg * w, t, w);
	memcpy(rt.conf + seg * w, t, w);
	rt.have |= 1u << seg;
	rt.filled |= 1u << seg;
	for (i = 0; i < 16 * w; i++)
		if (rt.conf[i] == 0x0d) {
			end = i;
			break;
		}
	mask = end >= 0 ? (1u << (end / w + 1)) - 1 : 0xffff;
	if ((rt.filled & mask) != mask)
		return;
	rt.filled = 0;
	len = end >= 0 ? end : 16 * w;
	while (len > 0 && rt.conf[len - 1] == ' ')
		len--;
	if (!len || (len == rt.lastlen && !memcmp(rt.last, rt.conf, len)))
		return;
	memcpy(rt.last, rt.conf, len);
	rt.lastlen = len;
	put_text("rt", rt.conf, len);
}

static int daemon_loop(unsigned short f)
{
	struct pollfd pf = { .fd = 0, .events = POLLIN };
	char line[64];
	size_t fill = 0;
	int tick = 0;
	uint16_t on = 1;
	uint16_t id = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	xioctl(FM_IOCTL_GETCHIPID, &id, "GETCHIPID");
	printf("on %04x\n", id);
	xioctl(FM_IOCTL_RDS_ONOFF, &on, "RDS_ONOFF");
	rt_reset();
	printf("freq %u\n", f);
	while (!stop) {
		int r = poll(&pf, 1, 40);	/* raw RDS: the driver keeps one chunk */

		if (r > 0) {
			ssize_t n = read(0, line + fill, sizeof(line) - 1 - fill);
			char *nl;

			if (n <= 0)
				break;	/* the app is gone */
			fill += n;
			line[fill] = 0;
			while ((nl = strchr(line, '\n'))) {
				*nl = 0;
				if (!strncmp(line, "tune ", 5)) {
					unsigned v = (unsigned)atoi(line + 5);

					if (v >= 8750 && v <= 10800 && !tune(v))
						f = v;
				} else if (!strcmp(line, "scan")) {
					int k;

					xioctl(FM_IOCTL_PRE_SEARCH, NULL, "PRE_SEARCH");
					k = scan_band(scan_found);
					xioctl(FM_IOCTL_RESTORE_SEARCH, NULL, "RESTORE_SEARCH");
					printf("scanned %d\n", k);
					tune(f);
				} else if (!strncmp(line, "mono ", 5)) {
					int32_t m = atoi(line + 5);	/* 1 forced mono, 0 auto */

					xioctl(FM_IOCTL_SETMONOSTERO, &m, "SETMONOSTERO");
				} else if (!strcmp(line, "blocks")) {
					uint16_t g = 0, b = 0;	/* RDS block counters */

					ioctl(fd, FM_IOCTL_GETGOODBCNT, &g);
					ioctl(fd, FM_IOCTL_GETBADBNT, &b);
					printf("blocks %u %u\n", g, b);
				} else if (!strcmp(line, "groups")) {
					int t;

					printf("groups %u", gcnt.total);
					for (t = 0; t < 16; t++) {
						if (gcnt.groupA[t])
							printf(" %dA:%u", t, gcnt.groupA[t]);
						if (gcnt.groupB[t])
							printf(" %dB:%u", t, gcnt.groupB[t]);
					}
					printf("\n");
				} else if (!strcmp(line, "quit")) {
					stop = 1;
				}
				fill -= nl + 1 - line;
				memmove(line, nl + 1, fill + 1);
			}
			if (fill >= sizeof(line) - 1)
				fill = 0;	/* junk without newline */
			continue;
		}
		{
			/* PS[3] holds the driver's confirmed programme name: print it
			 * when it changes; the radio text comes from rds_feed() */
			static unsigned char ps[8];
			struct rds_t rds;

			memset(&rds, 0, sizeof(rds));
			struct rds_raw_t raw;

			if (retuned) {
				memset(ps, 0, sizeof(ps));
				rt_reset();
				retuned = 0;
			}
			memset(&raw, 0, sizeof(raw));
			if (ioctl(fd, FM_IOCTL_RDS_GET_LOG, &raw) == 0 && raw.len > 4) {
				int i, cnt = (raw.len - 4) / (int)sizeof(struct rds_packet_t);

				for (i = 0; i < cnt && i < 12; i++)
					rds_feed((struct rds_packet_t *)(raw.data + 4) + i);
			}
			if (++tick % 6)
				continue;	/* the programme name 4 times a second */
			memset(&rds, 0, sizeof(rds));
			if (read(fd, &rds, sizeof(rds)) == (ssize_t)sizeof(rds))
				gcnt = rds.gc;
			if (rds.event_status && rds.PS_Data.PS[3][0] &&
			    memcmp(ps, rds.PS_Data.PS[3], 8)) {
				memcpy(ps, rds.PS_Data.PS[3], 8);
				put_text("ps", ps, 8);
			}
		}
		if (tick % 24 == 0) {
			int32_t rssi = 0;
			uint16_t st = 0;

			ioctl(fd, FM_IOCTL_GETRSSI, &rssi);
			ioctl(fd, FM_IOCTL_GETMONOSTERO, &st);
			printf("sig %d %d\n", rssi, st ? 1 : 0);
		}
	}
	return 0;
}

static void raw_dump(int secs)
{
	uint16_t on = 1;
	long n = 0, until = secs * 50;

	xioctl(FM_IOCTL_RDS_ONOFF, &on, "RDS_ONOFF");
	while (!stop && n++ < until) {
		struct rds_raw_t r;
		int i, cnt;

		memset(&r, 0, sizeof(r));
		if (ioctl(fd, FM_IOCTL_RDS_GET_LOG, &r) == 0 && r.len > 4) {
			cnt = (r.len - 4) / (int)sizeof(struct rds_packet_t);
			for (i = 0; i < cnt; i++) {
				struct rds_packet_t *p = (void *)(r.data + 4) + i * sizeof(*p);

				printf("%ld %04x %04x %04x %04x crc=%04x cbc=%04x\n", n * 20, p->blkA,
				       p->blkB, p->blkC, p->blkD, p->crc, p->cbc);
			}
			fflush(stdout);
		}
		usleep(20000);
	}
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: fm_tool play <MHz> [s] | scan | info <MHz> | daemon <MHz>\n");
		return 2;
	}
	fd = open("/dev/fm", O_RDWR);
	if (fd < 0) {
		perror("/dev/fm");
		return 1;
	}
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);

	if (!strcmp(argv[1], "scan")) {
		int n;

		if (powerup(8750) < 0)
			return 1;
		usleep(300000);
		n = scan_band(scan_print);
		fprintf(stderr, "%d stations\n", n);
	} else if (argc >= 4 && !strcmp(argv[1], "raw")) {
		if (powerup(mhz(argv[2])) < 0)
			return 1;
		raw_dump(atoi(argv[3]));
	} else if (argc >= 3 && !strcmp(argv[1], "daemon")) {
		signal(SIGPIPE, on_signal);
		if (powerup(mhz(argv[2])) < 0)
			return 1;
		daemon_loop(mhz(argv[2]));
	} else if (argc >= 3 && (!strcmp(argv[1], "play") || !strcmp(argv[1], "info"))) {
		unsigned short f = mhz(argv[2]);
		int secs = argc > 3 ? atoi(argv[3]) : -1;

		if (powerup(f) < 0)
			return 1;
		usleep(300000);
		status(f);
		if (!strcmp(argv[1], "play"))
			while (!stop && secs != 0) {
				sleep(5);
				if (secs > 0)
					secs = secs > 5 ? secs - 5 : 0;
				status(f);
			}
	} else {
		fprintf(stderr, "unknown command\n");
		return 2;
	}
	powerdown();
	close(fd);
	return 0;
}
