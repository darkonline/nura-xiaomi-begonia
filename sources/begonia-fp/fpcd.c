/* fpcd — fingerprint service for begonia: keeps the stock FPC trusted
 * application (run in-process by the fpc_run loader) and the FPC1511
 * sensor, and serves one client (the libfprint driver "begonia_fpc")
 * over a Unix socket with a line protocol:
 *
 *   client -> fpcd             fpcd -> client
 *   ENROLL                     PROGRESS <touches left> | RETRY <why> ...
 *                              then DONE <id> | ERROR <code>
 *   IDENTIFY                   RETRY <why> ... then MATCH <id> | NOMATCH
 *   LIST                       IDS <n> <id>...
 *   DELETE <id>                OK | ERROR <code>
 *   CLEAR                      OK
 *   CANCEL (during an op)      CANCELLED
 *   (any op)                   FINGER_DOWN / FINGER_UP events as they happen
 *
 * Templates live in the TA's database, kept in STORAGE/templates.db
 * (root only) and written after every change.
 *
 *   fpcd -t TA.elf -s /var/lib/begonia-fp -l /run/begonia-fpcd.sock
 */
#define FPC_NO_MAIN
#include "fpc_run.c"

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>

static int irq_fd = -1, rst_fd = -1, cl = -1;
static char rbuf[512];
static int rlen, cancelled;
/* a command that arrived while an operation waited for the finger: run it next
 * (fprintd sends ENROLL right after the NOMATCH of its duplicate check) */
static char pending[128];

static int req_line(int chip, int off, uint64_t flags, int val)
{
	struct gpio_v2_line_request r = {0};
	r.offsets[0] = off;
	r.num_lines = 1;
	strcpy(r.consumer, "fpcd");
	r.config.flags = flags;
	if (flags & GPIO_V2_LINE_FLAG_OUTPUT) {
		r.config.num_attrs = 1;
		r.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
		r.config.attrs[0].attr.values = val;
		r.config.attrs[0].mask = 1;
	}
	if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &r) < 0)
		die("gpio line");
	return r.fd;
}

static void gpio_setup(void)
{
	int chip = open("/dev/gpiochip0", O_RDWR);
	if (chip < 0)
		die("gpiochip0");
	rst_fd = req_line(chip, GPIO_RST, GPIO_V2_LINE_FLAG_OUTPUT, 1);
	irq_fd = req_line(chip, GPIO_IRQ, GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_EDGE_RISING, 0);
	close(chip);
}

static int irq_level(void)
{
	struct gpio_v2_line_values v = { .mask = 1 };
	if (ioctl(irq_fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &v) < 0)
		die("irq level");
	return v.bits & 1;
}

static void irq_flush(void)
{
	struct gpio_v2_line_event ev;
	struct pollfd p = { irq_fd, POLLIN, 0 };
	while (poll(&p, 1, 0) > 0 && (p.revents & POLLIN))
		if (read(irq_fd, &ev, sizeof ev) <= 0)
			break;
}

static void sensor_reset(void)
{
	struct gpio_v2_line_values v = { .bits = 0, .mask = 1 };
	ioctl(rst_fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v);
	msleep(5);
	v.bits = 1;
	ioctl(rst_fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v);
	msleep(5);
}

static void say(const char *f, ...)
{
	char b[256];
	va_list ap;
	va_start(ap, f);
	int n = vsnprintf(b, sizeof b - 1, f, ap);
	va_end(ap);
	b[n++] = '\n';
	if (cl >= 0 && send(cl, b, n, MSG_NOSIGNAL) < 0) {
		close(cl);
		cl = -1;
	}
	fprintf(stderr, "> %.*s", n, b);
}

/* one line from the client (blocking up to ms; -1 forever); 1 = got */
static int client_line(char *out, size_t sz, int ms)
{
	for (;;) {
		char *nl = memchr(rbuf, '\n', rlen);
		if (nl) {
			size_t n = nl - rbuf;
			if (n >= sz) n = sz - 1;
			memcpy(out, rbuf, n);
			out[n] = 0;
			if (n && out[n - 1] == '\r') out[n - 1] = 0;
			rlen -= nl + 1 - rbuf;
			memmove(rbuf, nl + 1, rlen);
			return 1;
		}
		if (cl < 0)
			return -1;
		struct pollfd p = { cl, POLLIN, 0 };
		int r = poll(&p, 1, ms);
		if (r == 0)
			return 0;
		if (r < 0) {
			if (errno == EINTR) continue;
			return -1;
		}
		int n = recv(cl, rbuf + rlen, sizeof rbuf - rlen, 0);
		if (n <= 0) {
			close(cl);
			cl = -1;
			return -1;
		}
		rlen += n;
		if (rlen == sizeof rbuf)
			rlen = 0;
	}
}

/* wait for the finger-down interrupt; 0 = touch, -1 = cancelled/gone */
static int wait_touch(void)
{
	for (;;) {
		if (irq_level())
			return 0;
		struct pollfd p[2] = { { irq_fd, POLLIN, 0 }, { cl, POLLIN, 0 } };
		int r = poll(p, cl >= 0 ? 2 : 1, 1000);
		if (r < 0 && errno != EINTR)
			return -1;
		if (r > 0 && (p[0].revents & POLLIN)) {
			struct gpio_v2_line_event ev;
			read(irq_fd, &ev, sizeof ev);
			return 0;
		}
		if (cl < 0)
			return -1;
		if (r > 0 && (p[1].revents & (POLLIN | POLLHUP | POLLERR))) {
			char l[64];
			int g = client_line(l, sizeof l, 0);
			if (g < 0 || !strcmp(l, "CANCEL")) {
				cancelled = 1;
				return -1;
			}
			if (g == 1 && l[0]) {
				/* a new command means the client gave up on this one */
				snprintf(pending, sizeof pending, "%s", l);
				cancelled = 1;
				return -1;
			}
		}
	}
}

/* presence query (sensor sub 1: 0 while a finger is on it) until lifted */
static void wait_lift(void)
{
	for (int t = 0; t < 15000; t += 100) {
		if (cmd(10, 1, 0x1000, NULL, 0) != 0)
			break;
		char l[128];
		if (cl >= 0 && client_line(l, sizeof l, 100) == 1) {
			if (!strcmp(l, "CANCEL")) {
				cancelled = 1;
				break;
			}
			if (l[0])
				snprintf(pending, sizeof pending, "%s", l);
		}
		if (cl < 0)
			msleep(100);
	}
	say("FINGER_UP");
}

/* arm detection, wait, capture: 0 = image, 1 = bad image, -1 = cancelled */
static int touch_capture(void)
{
	cmd(10, 3, 0x1000, NULL, 0);
	irq_flush(); /* arming itself pulses the line */
	if (wait_touch() < 0)
		return -1;
	say("FINGER_DOWN");
	return cmd(10, 4, 0x1000, NULL, 0) == 0 ? 0 : 1;
}

static const char *db_path = "templates.db";

static int db_store(void)
{
	uint32_t size, chunk = 0x3ff00, done = 0;
	cmd(4, 6, 0x1000, NULL, 0);
	size = ((uint32_t *)cmdbuf)[2];
	if (!size || size > (64u << 20))
		return -1;
	uint8_t *db = malloc(size);
	uint32_t a[3] = { 0, 0, size };
	if (!db || cmd(4, 14, 0x1000, a, 3) < 0) { free(db); return -1; }
	while (done < size) {
		uint32_t n = size - done < chunk ? size - done : chunk, ctx[4] = {0};
		uint32_t bl = 12 + n < 0x1000 ? 0x1000 : 12 + n;
		memset(cmdbuf, 0, bl);
		((uint32_t *)cmdbuf)[0] = 4;
		((uint32_t *)cmdbuf)[1] = 16;
		((uint32_t *)cmdbuf)[2] = n;
		invoke(ctx, cmdbuf, bl);
		if ((int)ctx[2] < 0 || ctx[2] != size - done - n) { free(db); cmd(4, 15, 0x1000, NULL, 0); return -1; }
		memcpy(db + done, cmdbuf + 12, n);
		done += n;
	}
	cmd(4, 15, 0x1000, NULL, 0);
	char tmp[256];
	snprintf(tmp, sizeof tmp, "%s.new", db_path);
	int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	int ok = fd >= 0 && write(fd, db, size) == (ssize_t)size && fsync(fd) == 0;
	if (fd >= 0) close(fd);
	free(db);
	if (!ok || rename(tmp, db_path)) { unlink(tmp); return -1; }
	fprintf(stderr, "template db stored (%u bytes)\n", size);
	return 0;
}

static int db_load(void)
{
	FILE *f = fopen(db_path, "rb");
	if (!f)
		return -1;
	fseek(f, 0, SEEK_END);
	uint32_t size = ftell(f), chunk = 0x3ff00, done = 0;
	rewind(f);
	uint8_t *db = malloc(size + 1);
	if (!db || fread(db, 1, size, f) != size) { fclose(f); free(db); return -1; }
	fclose(f);
	uint32_t a[3] = { 0, 1, size };
	if (cmd(4, 14, 0x1000, a, 3) < 0) { free(db); return -1; }
	while (done < size) {
		uint32_t n = size - done < chunk ? size - done : chunk, ctx[4] = {0};
		uint32_t bl = 12 + n < 0x1000 ? 0x1000 : 12 + n;
		memset(cmdbuf, 0, bl);
		((uint32_t *)cmdbuf)[0] = 4;
		((uint32_t *)cmdbuf)[1] = 17;
		((uint32_t *)cmdbuf)[2] = n;
		memcpy(cmdbuf + 12, db + done, n);
		invoke(ctx, cmdbuf, bl);
		if ((int)ctx[2] < 0 || ctx[2] != size - done - n) { free(db); cmd(4, 15, 0x1000, NULL, 0); return -1; }
		done += n;
	}
	free(db);
	int r = cmd(4, 15, 0x1000, NULL, 0);
	fprintf(stderr, "template db loaded (%u bytes): %d\n", size, r);
	return r < 0 ? -1 : 0;
}

static void db_reset(void)
{
	if (db_load() < 0)
		cmd(11, 7, 0x1000, NULL, 0); /* empty database */
}

static int list_ids(uint32_t *ids, int max)
{
	uint32_t a[1] = { max };
	if (cmd(11, 8, 0x1000, a, 1) < 0)
		return -1;
	uint32_t n = ((uint32_t *)cmdbuf)[2];
	if (n > (uint32_t)max) n = max;
	memcpy(ids, cmdbuf + 12, n * 4);
	return n;
}

static void op_enroll(void)
{
	int st = cmd(11, 1, 0x1000, NULL, 0);
	if (st < 0) { say("ERROR %d", st); return; }
	int last = -1;
	for (;;) {
		int c = touch_capture();
		if (c < 0) break;
		if (c > 0) {
			say("RETRY capture");
		} else {
			st = cmd(11, 2, 0x1000, NULL, 0);
			int rem = ((uint32_t *)cmdbuf)[2];
			if (st < 0) say("RETRY quality");
			else if (rem == 0) break;
			else if (last >= 0 && rem >= last) say("RETRY duplicate");
			else { say("PROGRESS %d", rem); last = rem; }
		}
		wait_lift();
		if (cancelled || cl < 0) break;
	}
	if (cancelled || cl < 0) {
		db_reset(); /* drop the half-done enrolment */
		if (cancelled && !pending[0]) say("CANCELLED");
		return;
	}
	st = cmd(11, 3, 0x1000, NULL, 0);
	uint32_t id = ((uint32_t *)cmdbuf)[2];
	if (st < 0) { db_reset(); say("ERROR %d", st); return; }
	if (db_store() < 0) { say("ERROR store"); return; }
	wait_lift();
	say("DONE %u", id);
}

static void op_identify(void)
{
	uint32_t ids[32];
	int have = list_ids(ids, 32), bad = 0;
	for (;;) {
		int c = touch_capture();
		if (c < 0) break;
		if (c > 0) { say("RETRY capture"); wait_lift(); if (cancelled) break; continue; }
		if (have <= 0) { /* nothing to match against (fprintd's duplicate check) */
			say("NOMATCH");
			wait_lift();
			return;
		}
		int st = cmd(11, 4, 0x1000, NULL, 0);
		uint32_t *w = (uint32_t *)cmdbuf;
		uint32_t id = w[2], decision = w[6], score = w[7];
		if (st < 0) {
			fprintf(stderr, "identify: error %d\n", st);
			if (++bad >= 5) { say("NOMATCH"); wait_lift(); return; }
			say("RETRY quality"); wait_lift(); if (cancelled) break; continue;
		}
		fprintf(stderr, "identify: decision %u id %u score %u quality %u\n", decision, id, score, w[4]);
		if (decision == 1) {
			if (cmd(11, 5, 0x1000, NULL, 0) >= 0 && ((uint32_t *)cmdbuf)[2])
				db_store();
			say("MATCH %u", id);
		} else {
			say("NOMATCH");
		}
		wait_lift();
		return;
	}
	if (cancelled && !pending[0]) say("CANCELLED");
}

/* time spent suspended so far (BOOTTIME runs during suspend, MONOTONIC not) */
static double slept(void)
{
	struct timespec b, m;
	clock_gettime(CLOCK_BOOTTIME, &b);
	clock_gettime(CLOCK_MONOTONIC, &m);
	return (b.tv_sec - m.tv_sec) + (b.tv_nsec - m.tv_nsec) / 1e9;
}

static double slept_seen;

/* after a system suspend the sensor may have lost its state: open it again */
static void sensor_check(void)
{
	double s = slept();
	if (s - slept_seen < 0.5)
		return;
	slept_seen = s;
	sensor_reset();
	int st = cmd(10, 0, 0x1000, NULL, 0);
	cmd(10, 5, 0x1000, NULL, 0);
	fprintf(stderr, "after suspend: sensor reopened (%d)\n", st);
}

static void serve(const char *line)
{
	cancelled = 0;
	if (!strcmp(line, "ENROLL") || !strcmp(line, "IDENTIFY") || !strncmp(line, "VERIFY", 6))
		sensor_check();
	if (!strcmp(line, "ENROLL")) {
		op_enroll();
	} else if (!strcmp(line, "IDENTIFY") || !strncmp(line, "VERIFY", 6)) {
		op_identify();
	} else if (!strcmp(line, "LIST")) {
		uint32_t ids[32];
		int n = list_ids(ids, 32);
		if (n < 0) { say("ERROR list"); goto out; }
		char b[400]; int o = snprintf(b, sizeof b, "IDS %d", n);
		for (int i = 0; i < n; i++) o += snprintf(b + o, sizeof b - o, " %u", ids[i]);
		say("%s", b);
	} else if (!strncmp(line, "DELETE ", 7)) {
		uint32_t a[1] = { strtoul(line + 7, NULL, 10) };
		int st = cmd(11, 9, 0x1000, a, 1);
		if (st < 0) say("ERROR %d", st);
		else say(db_store() < 0 ? "ERROR store" : "OK");
	} else if (!strcmp(line, "CLEAR")) {
		uint32_t ids[32];
		int n = list_ids(ids, 32);
		for (int i = 0; i < n; i++) { uint32_t a[1] = { ids[i] }; cmd(11, 9, 0x1000, a, 1); }
		say(db_store() < 0 ? "ERROR store" : "OK");
	} else if (!strcmp(line, "CANCEL")) {
		say("CANCELLED");
	} else {
		say("ERROR unknown");
	}
out:
	cmd(10, 5, 0x1000, NULL, 0); /* sensor back to deep sleep */
}

int main(int argc, char **argv)
{
	const char *tapath = NULL, *store = "/var/lib/begonia-fp", *sock = "/run/begonia-fpcd.sock";
	int o;
	verbose = 0;
	while ((o = getopt(argc, argv, "t:s:l:d:vh:")) != -1) {
		switch (o) {
		case 't': tapath = optarg; break;
		case 's': store = optarg; break;
		case 'l': sock = optarg; break;
		case 'd': break;
		case 'v': verbose = 1; break;
		case 'h': spi_hz = atoi(optarg); break;
		default: return 2;
		}
	}
	if (!tapath) { fprintf(stderr, "usage: fpcd -t TA.elf [-s dir] [-l socket] [-v]\n"); return 2; }
	cmd_print = 0;
	umask(077);
	mkdir(store, 0700);
	if (chdir(store)) die(store);
	load_ta(tapath);
	no_hat = 1;
	relocate();
	{	/* same as fpc_run -A */
		Elf32_Ehdr *eh = (Elf32_Ehdr *)ta;
		Elf32_Shdr *sh = (Elf32_Shdr *)(ta + eh->e_shoff);
		for (int i = 0; i < eh->e_shnum; i++) {
			if (sh[i].sh_type != SHT_DYNSYM) continue;
			Elf32_Sym *sy = (Elf32_Sym *)(ta + sh[i].sh_offset);
			const char *str = (char *)ta + sh[sh[i].sh_link].sh_offset;
			for (unsigned j = 0; j < sh[i].sh_size / sizeof *sy; j++)
				if (!strcmp(str + sy[j].st_name, "_ta_cfg"))
					((uint8_t *)sy[j].st_value)[4] = 0;
		}
	}
	spi = open("/dev/spidev0.0", O_RDWR);
	if (spi < 0) die("/dev/spidev0.0");
	gpio_setup();
	sensor_reset();
	int st = cmd(10, 0, 0x1000, NULL, 0);
	if (st < 0) { fprintf(stderr, "sensor open failed: %d\n", st); return 1; }
	cmd(10, 5, 0x1000, NULL, 0);
	cmd(11, 0, 0x1000, NULL, 0);
	uint32_t gid[1] = { 0 };
	cmd(11, 10, 0x1000, gid, 1);
	db_reset();
	slept_seen = slept();
	uint32_t ids[32];
	fprintf(stderr, "fpcd: sensor ready, %d template(s)\n", list_ids(ids, 32));

	int ls = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	struct sockaddr_un sa = { .sun_family = AF_UNIX };
	strncpy(sa.sun_path, sock, sizeof sa.sun_path - 1);
	unlink(sock);
	if (ls < 0 || bind(ls, (void *)&sa, sizeof sa) || listen(ls, 2)) die(sock);
	chmod(sock, 0600);
	printf("READY=1\n");
	fflush(stdout);
	for (;;) {
		if (cl < 0) {
			cl = accept4(ls, NULL, NULL, SOCK_CLOEXEC);
			rlen = 0;
			pending[0] = 0;
			if (cl < 0) continue;
			fprintf(stderr, "client connected\n");
		}
		char line[128];
		int g;
		if (pending[0]) {
			snprintf(line, sizeof line, "%s", pending);
			pending[0] = 0;
			g = 1;
		} else
			g = client_line(line, sizeof line, -1);
		if (g < 0) { fprintf(stderr, "client gone\n"); continue; }
		if (g == 1 && line[0]) {
			fprintf(stderr, "< %s\n", line);
			serve(line);
		}
	}
}
