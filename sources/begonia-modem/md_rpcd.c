// SPDX-License-Identifier: GPL-2.0
/*
 * md_rpcd - open replacement for MediaTek's ccci_rpcd
 *
 * The kernel answers most modem RPC requests itself; two go to user space
 * through /dev/ccci_rpc (wire format as for the FS channel, see md_fsd.c):
 *   0x400F IPC_RPC_QUERY_AP_SYS_PROPERTY: p0 = key (string)
 *          reply: value length incl. NUL? (int, = property_get() result),
 *                 value (strlen + 1 bytes)
 *   0x4010 IPC_RPC_SAR_TABLE_IDX_QUERY_OP: reply ret (int), index (int)
 * Unknown ops: reply one packet, -2 (as stock).
 *
 * Properties are looked up in the files given with -p (key=value lines,
 * first match wins), then androidboot.<x> on the kernel command line for
 * ro.boot.<x>.  Missing keys give "" like property_get() with no default.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define HDR_LEN 16
#define RESP_ID 0xffff0000u
#define PROP_VALUE_MAX 92

static const char *propfiles[16];
static int npropfiles;
static FILE *logf;

static void lg(const char *fmt, ...)
{
	struct timespec ts;
	va_list ap;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	fprintf(logf, "[%5ld.%03ld] ", (long)ts.tv_sec, ts.tv_nsec / 1000000);
	va_start(ap, fmt);
	vfprintf(logf, fmt, ap);
	va_end(ap);
	fflush(logf);
}

static uint32_t rd32(const uint8_t *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wr32(uint8_t *p, uint32_t v)
{
	p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}

static int prop_get(const char *key, char *val)
{
	char line[512];

	val[0] = 0;
	for (int i = 0; i < npropfiles; i++) {
		FILE *f = fopen(propfiles[i], "r");
		size_t kl = strlen(key);

		if (!f)
			continue;
		while (fgets(line, sizeof(line), f)) {
			if (!strncmp(line, key, kl) && line[kl] == '=') {
				char *v = line + kl + 1;

				v[strcspn(v, "\r\n")] = 0;
				snprintf(val, PROP_VALUE_MAX, "%s", v);
				fclose(f);
				return (int)strlen(val);
			}
		}
		fclose(f);
	}
	/* Android init derives ro.product.<x> from the partition values */
	if (!strncmp(key, "ro.product.", 11) && !strchr(key + 11, '.')) {
		static const char *src[] = { "product", "odm", "vendor", "system_ext", "system" };
		char k2[160];

		for (unsigned int i = 0; i < sizeof(src) / sizeof(src[0]); i++) {
			snprintf(k2, sizeof(k2), "ro.product.%s.%s", src[i], key + 11);
			if (prop_get(k2, val))
				return (int)strlen(val);
		}
	}
	if (!strncmp(key, "ro.boot.", 8)) {
		FILE *f = fopen("/proc/cmdline", "r");
		char cl[4096], pat[128], *p;

		if (f && fgets(cl, sizeof(cl), f)) {
			snprintf(pat, sizeof(pat), "androidboot.%s=", key + 8);
			p = strstr(cl, pat);
			if (p) {
				p += strlen(pat);
				p[strcspn(p, " \n")] = 0;
				snprintf(val, PROP_VALUE_MAX, "%s", p);
			}
		}
		if (f)
			fclose(f);
	}
	return (int)strlen(val);
}

int main(int argc, char **argv)
{
	static uint8_t buf[4096 + 256], out[4096 + 256];
	const char *dev = "/dev/ccci_rpc";
	int fd, opt;

	logf = stderr;
	while ((opt = getopt(argc, argv, "d:p:")) != -1) {
		if (opt == 'd')
			dev = optarg;
		else if (opt == 'p' && npropfiles < 16)
			propfiles[npropfiles++] = optarg;
		else {
			fprintf(stderr, "usage: %s [-d dev] [-p propfile]...\n", argv[0]);
			return 2;
		}
	}
	fd = open(dev, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		lg("open %s: %s\n", dev, strerror(errno));
		return 1;
	}
	lg("md_rpcd: %s, %d property files\n", dev, npropfiles);
	for (;;) {
		ssize_t r = read(fd, buf, sizeof(buf));
		uint32_t op, cnt, pos;
		uint8_t *pl, *keyp = NULL;
		uint32_t keylen = 0;
		int nout = 0;

		if (r < 0) {
			if (errno == EINTR || errno == EAGAIN)
				continue;
			lg("read: %s\n", strerror(errno));
			usleep(200000);
			continue;
		}
		if (r < HDR_LEN + 8) {
			lg("runt %zd\n", r);
			continue;
		}
		op = rd32(buf + HDR_LEN);
		cnt = rd32(buf + HDR_LEN + 4);
		pl = buf + HDR_LEN + 8;
		if (cnt && pl + 4 <= buf + r) {
			keylen = rd32(pl);
			keyp = pl + 4;
			if (keyp + keylen > buf + r)
				keylen = 0;
		}

		memcpy(out, buf, HDR_LEN);
		wr32(out, rd32(buf) & 0x7fffffffu);
		wr32(out + HDR_LEN, op | RESP_ID);
		pos = HDR_LEN + 8;

		if (op == 0x400f) {
			char key[PROP_VALUE_MAX + 32], val[PROP_VALUE_MAX];
			int len;
			uint32_t vl;

			snprintf(key, sizeof(key), "%.*s", (int)(keylen > sizeof(key) - 1 ?
				 sizeof(key) - 1 : keylen), keyp ? (char *)keyp : "");
			len = prop_get(key, val);
			vl = strlen(val) + 1;
			wr32(out + pos, 4); wr32(out + pos + 4, (uint32_t)len); pos += 8;
			wr32(out + pos, vl); memset(out + pos + 4, 0, (vl + 3) & ~3u);
			memcpy(out + pos + 4, val, vl); pos += 4 + ((vl + 3) & ~3u);
			nout = 2;
			lg("QUERY_AP_SYS_PROPERTY <%s> (keylen %u, strlen %zu) -> <%s> (%d)\n",
			   key, keylen, strlen(key), val, len);
		} else if (op == 0x4010) {
			wr32(out + pos, 4); wr32(out + pos + 4, 0); pos += 8;
			wr32(out + pos, 4); wr32(out + pos + 4, 0); pos += 8;
			nout = 2;
			lg("SAR_TABLE_IDX_QUERY -> 0\n");
		} else {
			char hx[3 * 64 + 1] = "";
			uint32_t n = r - HDR_LEN - 4 > 64 ? 64 : r - HDR_LEN - 4;

			for (uint32_t i = 0; i < n; i++)
				sprintf(hx + 3 * i, "%02x ", buf[HDR_LEN + 4 + i]);
			wr32(out + pos, 4); wr32(out + pos + 4, (uint32_t)-2); pos += 8;
			nout = 1;
			lg("unknown op %#x: %s\n", op, hx);
		}
		wr32(out + HDR_LEN + 4, nout);
		wr32(out + 4, pos);
		if (write(fd, out, pos) != (ssize_t)pos)
			lg("write: %s\n", strerror(errno));
	}
}
