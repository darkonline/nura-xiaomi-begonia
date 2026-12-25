/* fpc_run — run the stock FPC fingerprint trusted application (Microtrust
 * TA 7778c03f..., FPC1511 sensor SDK SW28.3) as a normal 32-bit process,
 * the way the vpud service runs the stock video daemon: the TA is plain
 * ARMv7 code with no system calls; its imports (SPI, log, time, random,
 * trusted storage, HMAC) are provided here on top of spidev, the GPIO
 * character device and plain files.
 *
 * The TA is not part of this source: it is read from the user's own
 * vendor partition backup.
 *
 *   fpc_run -t TA.elf  [-d /dev/spidev0.0] [-s STORAGE_DIR] STEP...
 *     STEP: c:MOD:SUB[:LEN]   invoke TA command (module, sub-command)
 *           w:MS              wait for the sensor interrupt (GPIO4 high)
 *           r:TYPE:FILE       debug retrieve (module 6) of the last image
 *           reset             hardware reset of the sensor
 *           sleep:MS
 *
 * Build: arm-linux-gnueabihf-gcc -O2 -marm -static
 *        -Wl,-Ttext-segment=0x40000000 -o fpc_run fpc_run.c
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <linux/gpio.h>
#include <linux/spi/spidev.h>

#define GPIO_RST 3
#define GPIO_IRQ 4

static int cmd_print = 1;
static int spi = -1, lines = -1, verbose = 1, spi_log, no_hat, dump_all;
static const char *spi_dump; /* prefix: save large SPI reads (images) */
static int spi_dump_n;
static unsigned spi_hz = 3000000;
static uint8_t *ta;
static size_t ta_size;

/* ---------- ELF loading ---------- */
#include <elf.h>

static void die(const char *m) { perror(m); exit(1); }

static uint32_t load_ta(const char *path)
{
	int fd = open(path, O_RDONLY);
	struct stat st;
	if (fd < 0 || fstat(fd, &st))
		die(path);
	ta_size = st.st_size;
	ta = malloc(ta_size);
	if (read(fd, ta, ta_size) != (ssize_t)ta_size)
		die("read ta");
	close(fd);
	Elf32_Ehdr *eh = (Elf32_Ehdr *)ta;
	if (memcmp(eh->e_ident, ELFMAG, 4) || eh->e_machine != EM_ARM) {
		fprintf(stderr, "not an ARM ELF\n");
		exit(1);
	}
	Elf32_Phdr *ph = (Elf32_Phdr *)(ta + eh->e_phoff);
	for (int i = 0; i < eh->e_phnum; i++) {
		if (ph[i].p_type != PT_LOAD)
			continue;
		uint32_t start = ph[i].p_vaddr & ~0xfffu;
		uint32_t end = (ph[i].p_vaddr + ph[i].p_memsz + 0xfff) & ~0xfffu;
		void *m = mmap((void *)start, end - start, PROT_READ | PROT_WRITE | PROT_EXEC,
			       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (m != (void *)start)
			die("mmap segment");
		memcpy((void *)ph[i].p_vaddr, ta + ph[i].p_offset, ph[i].p_filesz);
	}
	return eh->e_entry;
}

/* ---------- SHA-256 / HMAC for ut_pf_cp_* ---------- */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t b[64]; unsigned bl; } sha256;
static const uint32_t K[64] = {
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha_blk(sha256 *s, const uint8_t *p)
{
	uint32_t w[64], a, b, c, d, e, f, g, h;
	for (int i = 0; i < 16; i++)
		w[i] = p[4 * i] << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] +
		       (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10));
	a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3];
	e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];
	for (int i = 0; i < 64; i++) {
		uint32_t t1 = h + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
		uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
	}
	s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
	s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}
static void sha_init(sha256 *s)
{
	static const uint32_t iv[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
				       0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
	memcpy(s->h, iv, 32); s->n = 0; s->bl = 0;
}
static void sha_upd(sha256 *s, const uint8_t *p, size_t n)
{
	s->n += n;
	while (n--) {
		s->b[s->bl++] = *p++;
		if (s->bl == 64) { sha_blk(s, s->b); s->bl = 0; }
	}
}
static void sha_fin(sha256 *s, uint8_t *out)
{
	uint64_t bits = s->n * 8;
	uint8_t z = 0x80;
	sha_upd(s, &z, 1);
	z = 0;
	while (s->bl != 56) sha_upd(s, &z, 1);
	for (int i = 7; i >= 0; i--) { z = bits >> (8 * i); sha_upd(s, &z, 1); }
	for (int i = 0; i < 8; i++) {
		out[4 * i] = s->h[i] >> 24; out[4 * i + 1] = s->h[i] >> 16;
		out[4 * i + 2] = s->h[i] >> 8; out[4 * i + 3] = s->h[i];
	}
}
struct hmac { sha256 in; uint8_t k[64]; };

/* ---------- TA imports ---------- */
static void tlog(const char *f, ...)
{
	if (!verbose) return;
	va_list ap; va_start(ap, f); vfprintf(stderr, f, ap); va_end(ap);
}

static int x_log_msg(int level, const char *fmt, ...)
{
	char b[2048];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(b, sizeof b, fmt, ap);
	va_end(ap);
	if (verbose)
		fprintf(stderr, "TA[%d] %s", level, b);
	return 0;
}

static void hexdump(const char *p, const uint8_t *b, unsigned n)
{
	fprintf(stderr, "%s", p);
	for (unsigned i = 0; i < n && i < 24; i++) fprintf(stderr, " %02x", b[i]);
	fprintf(stderr, n > 24 ? " ... (%u)\n" : "\n", n);
}

/* One chip select, full duplex over tx_len + rx_len bytes: tx holds the
 * whole frame (command byte and dummies), rx mirrors it, so the data read
 * lands at rx + tx_len (what the TA's fpc_access layer copies back). */
static int x_spi(const uint8_t *tx, uint8_t *rx, uint32_t tx_len, uint32_t rx_len, void *cfg, int flag)
{
	struct spi_ioc_transfer t = {0};
	(void)cfg; (void)flag;
	t.tx_buf = (unsigned long)tx;
	t.rx_buf = (unsigned long)rx;
	t.len = tx_len + rx_len;
	t.speed_hz = spi_hz;
	t.bits_per_word = 8;
	if (ioctl(spi, SPI_IOC_MESSAGE(1), &t) < 0) {
		perror("spi");
		return -1;
	}
	if (spi_dump) {
		/* every transfer during a capture: u32 tx_len, u32 rx_len, tx, rx */
		char fn[600];
		snprintf(fn, sizeof fn, "%s.spi", spi_dump);
		FILE *f = fopen(fn, spi_dump_n++ ? "ab" : "wb");
		if (f) {
			uint32_t h[2] = { tx_len, rx_len };
			fwrite(h, 4, 2, f);
			fwrite(tx, 1, tx_len + rx_len, f);
			fwrite(rx, 1, tx_len + rx_len, f);
			fclose(f);
		}
	}
	if (spi_log) {
		hexdump("SPI tx", tx, tx_len + rx_len);
		hexdump("    rx", rx, tx_len + rx_len);
	}
	return 0;
}

static int x_time(uint32_t *sec, uint32_t *ms)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	*sec = ts.tv_sec;
	*ms = ts.tv_nsec / 1000000;
	return 0;
}

static int x_random(int kind, void *buf, uint32_t len)
{
	(void)kind;
	return getrandom(buf, len, 0) == (ssize_t)len ? 0 : -1;
}

static int x_hmac_key(uint8_t *buf, uint32_t len)
{
	/* device-local key; only protects the template database at rest */
	int fd = open("hmac.key", O_RDONLY);
	if (fd < 0) {
		uint8_t k[64];
		getrandom(k, sizeof k, 0);
		fd = open("hmac.key", O_WRONLY | O_CREAT | O_EXCL, 0600);
		if (fd >= 0) { write(fd, k, sizeof k); close(fd); }
		fd = open("hmac.key", O_RDONLY);
	}
	memset(buf, 0, len);
	if (fd >= 0) { read(fd, buf, len > 64 ? 64 : len); close(fd); }
	tlog("[km_get_hmac_key %u]\n", len);
	return 0;
}

struct cp_handle { int alg; struct hmac *h; };
static int x_cp_open(uint32_t *s, int alg, int mode)
{
	struct hmac *h = calloc(1, sizeof *h);
	tlog("[cp_open alg %d mode %#x]\n", alg, mode);
	s[0] = (uint32_t)h;
	return 0;
}
static int x_cp_close(uint32_t h) { free((void *)h); return 0; }
static int x_mc_start(uint32_t hh, const uint8_t *key, uint32_t klen, int a, int b)
{
	struct hmac *h = (void *)hh;
	uint8_t ip[64];
	(void)a; (void)b;
	memset(h->k, 0, 64);
	if (klen > 64) { sha256 s; sha_init(&s); sha_upd(&s, key, klen); sha_fin(&s, h->k); }
	else memcpy(h->k, key, klen);
	for (int i = 0; i < 64; i++) ip[i] = h->k[i] ^ 0x36;
	sha_init(&h->in);
	sha_upd(&h->in, ip, 64);
	return 0;
}
static int x_mc_update(uint32_t hh, const uint8_t *d, uint32_t n)
{
	sha_upd(&((struct hmac *)hh)->in, d, n);
	return 0;
}
static int x_mc_finish(uint32_t hh, uint8_t *out, uint32_t *olen)
{
	struct hmac *h = (void *)hh;
	uint8_t ih[32], op[64];
	sha256 o;
	sha_fin(&h->in, ih);
	for (int i = 0; i < 64; i++) op[i] = h->k[i] ^ 0x5c;
	sha_init(&o); sha_upd(&o, op, 64); sha_upd(&o, ih, 32); sha_fin(&o, out);
	*olen = 32;
	return 0;
}

static int x_ts_open(const char *name, int flags)
{
	int fd = open(name, (flags & 0x42) == 0x42 ? O_RDWR | O_CREAT : O_RDONLY, 0600);
	tlog("[ts_open %s %#x] = %d\n", name, flags, fd);
	return fd;
}
static int x_ts_read(int fd, void *b, uint32_t n) { return read(fd, b, n); }
static int x_ts_write(int fd, const void *b, uint32_t n) { return write(fd, b, n); }
static int x_ts_close(int fd) { return close(fd); }
static int x_ts_unlink(const char *n) { tlog("[ts_unlink %s]\n", n); return unlink(n) && errno != ENOENT ? -1 : 0; }
static int x_ts_eof(int fd)
{
	off_t c = lseek(fd, 0, SEEK_CUR), e = lseek(fd, 0, SEEK_END);
	lseek(fd, c, SEEK_SET);
	return c >= e;
}
static int x_ts_size(int fd)
{
	struct stat st;
	return fstat(fd, &st) ? -1 : (int)st.st_size;
}

static void x_unsupported(void)
{
	fprintf(stderr, "TA called an unsupported import (C++ exception?)\n");
	abort();
}
static void *x_null(void) { return NULL; }
static int x_main(void) { return 0; }

static const struct { const char *name; void *fn; } imports[] = {
	{ "vsprintf", vsprintf }, { "main", x_main }, { "memcmp", memcmp },
	{ "qsort", qsort }, { "abort", abort }, { "ut_pf_cp_close", x_cp_close },
	{ "__uClibc_main", x_unsupported }, { "ut_pf_spi_send_and_receive", x_spi },
	{ "ut_pf_cp_open", x_cp_open }, { "memset", memset }, { "ut_pf_ts_unlink", x_ts_unlink },
	{ "malloc", malloc }, { "__cxa_type_match", x_unsupported }, { "memmove", memmove },
	{ "_Jv_RegisterClasses", x_null }, { "ut_pf_cp_rd_random", x_random },
	{ "__cxa_begin_cleanup", x_unsupported }, { "ut_pf_ts_write", x_ts_write },
	{ "ut_pf_log_msg", x_log_msg }, { "ut_pf_km_get_hmac_key", x_hmac_key },
	{ "ut_pf_ts_read", x_ts_read }, { "strncpy", strncpy },
	{ "ut_pf_time_get_system_time", x_time }, { "raise", raise }, { "ut_pf_ts_eof", x_ts_eof },
	{ "ut_pf_cp_mc_start", x_mc_start }, { "ut_pf_cp_mc_finish", x_mc_finish },
	{ "__gnu_Unwind_Find_exidx", x_unsupported }, { "ut_pf_ts_open", x_ts_open },
	{ "free", free }, { "ut_pf_cp_mc_update", x_mc_update }, { "ut_pf_ts_close", x_ts_close },
	{ "ut_pf_ts_cp_read", x_ts_read }, { "ut_pf_ts_cp_size", x_ts_size },
	{ "sprintf", sprintf }, { "ut_pf_ts_cp_write", x_ts_write }, { "memcpy", memcpy },
	{ "strlen", strlen }, { "__cxa_call_unexpected", x_unsupported },
};

static void *import_fn(const char *n)
{
	for (unsigned i = 0; i < sizeof imports / sizeof *imports; i++)
		if (!strcmp(imports[i].name, n))
			return imports[i].fn;
	fprintf(stderr, "no import %s\n", n);
	exit(1);
}

static void relocate(void)
{
	Elf32_Ehdr *eh = (Elf32_Ehdr *)ta;
	Elf32_Shdr *sh = (Elf32_Shdr *)(ta + eh->e_shoff);
	for (int i = 0; i < eh->e_shnum; i++) {
		if (sh[i].sh_type != SHT_REL)
			continue;
		Elf32_Shdr *sym = &sh[sh[i].sh_link], *str = &sh[sym->sh_link];
		Elf32_Rel *r = (Elf32_Rel *)(ta + sh[i].sh_offset);
		for (unsigned j = 0; j < sh[i].sh_size / sizeof *r; j++) {
			unsigned t = ELF32_R_TYPE(r[j].r_info), s = ELF32_R_SYM(r[j].r_info);
			Elf32_Sym *sy = (Elf32_Sym *)(ta + sym->sh_offset) + s;
			const char *n = (char *)ta + str->sh_offset + sy->st_name;
			if (t == R_ARM_JUMP_SLOT || t == R_ARM_GLOB_DAT)
				*(uint32_t *)r[j].r_offset = (uint32_t)import_fn(n);
			else {
				fprintf(stderr, "relocation type %u for %s\n", t, n);
				exit(1);
			}
		}
	}
}

/* ---------- GPIO ---------- */
static void gpio_open(void)
{
	struct gpio_v2_line_request req = {0};
	int chip = open("/dev/gpiochip0", O_RDWR);
	if (chip < 0)
		die("gpiochip0");
	req.offsets[0] = GPIO_RST;
	req.offsets[1] = GPIO_IRQ;
	req.num_lines = 2;
	strcpy(req.consumer, "fpc_run");
	req.config.flags = GPIO_V2_LINE_FLAG_INPUT;
	req.config.num_attrs = 2;
	req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_FLAGS;
	req.config.attrs[0].attr.flags = GPIO_V2_LINE_FLAG_OUTPUT;
	req.config.attrs[0].mask = 1;
	req.config.attrs[1].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
	req.config.attrs[1].attr.values = 1;
	req.config.attrs[1].mask = 1;
	if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req) < 0)
		die("gpio line");
	lines = req.fd;
	close(chip);
}
static void set_rst(int v)
{
	struct gpio_v2_line_values lv = { .bits = v ? 1 : 0, .mask = 1 };
	if (ioctl(lines, GPIO_V2_LINE_SET_VALUES_IOCTL, &lv) < 0)
		die("set reset");
}
static int get_irq(void)
{
	struct gpio_v2_line_values lv = { .mask = 2 };
	if (ioctl(lines, GPIO_V2_LINE_GET_VALUES_IOCTL, &lv) < 0)
		die("get irq");
	return !!(lv.bits & 2);
}
static void msleep(int ms) { struct timespec t = { ms / 1000, (ms % 1000) * 1000000L }; nanosleep(&t, 0); }
static int wait_irq(int ms)
{
	for (int t = 0; t <= ms; t++) {
		if (get_irq())
			return t;
		msleep(1);
	}
	return -1;
}

/* ---------- commands ---------- */
typedef int (*invoke_fn)(uint32_t *ctx, void *buf, uint32_t len);
static invoke_fn invoke = (invoke_fn)0xe3e0;
static uint8_t cmdbuf[0x40000] __attribute__((aligned(16)));

static int cmd(uint32_t mod, uint32_t sub, uint32_t len, const uint32_t *args, int nargs)
{
	uint32_t ctx[4] = {0};
	memset(cmdbuf, 0, len);
	((uint32_t *)cmdbuf)[0] = mod;
	((uint32_t *)cmdbuf)[1] = sub;
	for (int i = 0; i < nargs; i++)
		((uint32_t *)cmdbuf)[2 + i] = args[i];
	int r = invoke(ctx, cmdbuf, len);
	uint32_t *w = (uint32_t *)cmdbuf;
	if (!cmd_print)
		return (int)ctx[2];
	printf("cmd %#x:%u -> ret %d status %d (%#x); words:", mod, sub, r, (int)ctx[2], ctx[2]);
	for (int i = 2; i < 12; i++) printf(" %08x", w[i]);
	printf("\n");
	fflush(stdout);
	return (int)ctx[2];
}

/* Debug container from retrieve type 0: header up to 0x10c, then blocks
 * {u32 type, u32 size, payload[size], u32}. Block 0xc is the 8-bit image:
 * {u32 bytes, u32 width, u32 height, u32 bpp, u32, u32, u32, pixels}. */
static int save_pgm(const uint8_t *c, uint32_t n, const char *file)
{
	uint32_t o = 0x10c;
	while (o + 8 <= n) {
		uint32_t t = *(uint32_t *)(c + o), sz = *(uint32_t *)(c + o + 4);
		if (o + 8 + sz > n)
			break;
		if (t == 0xc) {
			const uint32_t *h = (const uint32_t *)(c + o + 8);
			uint32_t w = h[1], ht = h[2];
			if (h[3] != 8 || !w || !ht || w * ht > h[0] || 28 + w * ht > sz) {
				o += 12 + sz;
				continue;
			}
			FILE *f = fopen(file, "wb");
			if (!f) { perror(file); return -1; }
			fprintf(f, "P5\n%u %u\n255\n", w, ht);
			fwrite(c + o + 8 + 28, 1, w * ht, f);
			fclose(f);
			printf("image %ux%u saved to %s\n", w, ht, file);
			return 0;
		}
		o += 12 + sz;
	}
	fprintf(stderr, "no 8-bit image block in the container\n");
	return -1;
}

static int retrieve(uint32_t type, uint32_t *size)
{
	cmd(6, 4, 0x70, NULL, 0);
	*size = ((uint32_t *)cmdbuf)[2];
	if (!*size || *size > sizeof cmdbuf - 16)
		return -1;
	uint32_t args[2] = { type, *size };
	return cmd(6, 1, *size + 16, args, 2);
}

#ifndef FPC_NO_MAIN
int main(int argc, char **argv)
{
	const char *tapath = NULL, *dev = "/dev/spidev0.0", *store = NULL;
	int o;
	while ((o = getopt(argc, argv, "t:d:s:qSADh:")) != -1) {
		switch (o) {
		case 't': tapath = optarg; break;
		case 'd': dev = optarg; break;
		case 's': store = optarg; break;
		case 'q': verbose = 0; break;
		case 'S': spi_log = 1; break;
		case 'A': no_hat = 1; break;
		case 'D': dump_all = 1; break;
		case 'h': spi_hz = atoi(optarg); break;
		default: return 2;
		}
	}
	if (!tapath) {
		fprintf(stderr, "usage: fpc_run -t TA.elf [-d spidev] [-s dir] [-q] [-S] [-h hz] STEP...\n");
		return 2;
	}
	if (store && chdir(store))
		die(store);
	load_ta(tapath);
	relocate();
	if (no_hat) {
		/* _ta_cfg byte 4: end_enrol needs an Android hardware auth token
		 * (PIN just entered). On Linux fprintd/polkit authorise enrolment. */
		Elf32_Ehdr *eh = (Elf32_Ehdr *)ta;
		Elf32_Shdr *sh = (Elf32_Shdr *)(ta + eh->e_shoff);
		for (int i = 0; i < eh->e_shnum; i++) {
			if (sh[i].sh_type != SHT_DYNSYM)
				continue;
			Elf32_Sym *sy = (Elf32_Sym *)(ta + sh[i].sh_offset);
			const char *str = (char *)ta + sh[sh[i].sh_link].sh_offset;
			for (unsigned j = 0; j < sh[i].sh_size / sizeof *sy; j++)
				if (!strcmp(str + sy[j].st_name, "_ta_cfg"))
					((uint8_t *)sy[j].st_value)[4] = 0;
		}
	}
	spi = open(dev, O_RDWR);
	if (spi < 0)
		die(dev);
	gpio_open();
	for (int i = optind; i < argc; i++) {
		char *a = argv[i];
		if (!strncmp(a, "c:", 2)) {
			uint32_t v[12]; int n = 0;
			char *p = a + 2;
			while (*p && n < 12) { v[n++] = strtoul(p, &p, 0); if (*p == ':') p++; }
			if (n < 2) { fprintf(stderr, "bad %s\n", a); return 2; }
			uint32_t len = n > 2 ? v[2] : 0x1000;
			cmd(v[0], v[1], len, v + 3, n - 3);
		} else if (!strncmp(a, "w:", 2)) {
			int t = wait_irq(atoi(a + 2));
			printf("irq: %s (%d ms)\n", t < 0 ? "timeout" : "high", t);
			fflush(stdout);
		} else if (!strcmp(a, "reset")) {
			set_rst(0); msleep(5); set_rst(1); msleep(5);
			printf("reset done, irq line %d\n", get_irq());
		} else if (!strncmp(a, "sleep:", 6)) {
			msleep(atoi(a + 6));
		} else if (!strncmp(a, "store:", 6) || !strncmp(a, "load:", 5)) {
			/* template database to/from a file, as the stock HAL does:
			 * 4:6 size, 4:14 {dir, size}, chunks 4:16 (read) / 4:17 (write)
			 * with {len, data @12} returning the bytes left, 4:15 finish */
			int st = a[0] == 's';
			const char *file = strchr(a, ':') + 1;
			uint32_t size, chunk = 0x3ff00, done = 0;
			uint8_t *db;
			if (st) {
				cmd(4, 6, 0x1000, NULL, 0);
				size = ((uint32_t *)cmdbuf)[2];
				db = malloc(size + 1);
			} else {
				FILE *f = fopen(file, "rb");
				if (!f) { perror(file); return 1; }
				fseek(f, 0, SEEK_END); size = ftell(f); rewind(f);
				db = malloc(size + 1);
				if (fread(db, 1, size, f) != size) { perror(file); return 1; }
				fclose(f);
			}
			uint32_t args[3] = { 0, st ? 0 : 1, size };
			if (cmd(4, 14, 0x1000, args, 3) < 0) { fprintf(stderr, "4:14 failed\n"); return 1; }
			while (done < size) {
				uint32_t n = size - done < chunk ? size - done : chunk;
				uint32_t a1[1] = { n };
				if (!st) {
					memset(cmdbuf, 0, 12 + n < 0x1000 ? 0x1000 : 12 + n);
					memcpy(cmdbuf + 12, db + done, n);
				}
				uint32_t ctx[4] = {0};
				if (st) memset(cmdbuf, 0, 12 + n < 0x1000 ? 0x1000 : 12 + n);
				((uint32_t *)cmdbuf)[0] = 4;
				((uint32_t *)cmdbuf)[1] = st ? 16 : 17;
				((uint32_t *)cmdbuf)[2] = a1[0];
				invoke(ctx, cmdbuf, 12 + n < 0x1000 ? 0x1000 : 12 + n);
				int left = (int)ctx[2];
				printf("db chunk %u at %u: left %d\n", n, done, left);
				if (left < 0 || (uint32_t)left != size - done - n) { fprintf(stderr, "db transfer failed\n"); return 1; }
				if (st) memcpy(db + done, cmdbuf + 12, n);
				done += n;
			}
			printf("db finish: %d\n", cmd(4, 15, 0x1000, NULL, 0));
			if (st) {
				FILE *f = fopen(file, "wb");
				if (!f) { perror(file); return 1; }
				fwrite(db, 1, size, f);
				fclose(f);
			}
			printf("template db %s: %u bytes\n", st ? "stored" : "loaded", size);
			free(db);
			fflush(stdout);
		} else if (!strncmp(a, "enrol:", 6) || !strncmp(a, "ident:", 6)) {
			/* enrol:MAX — begin_enrol was sent; touches until the TA asks
			 * for none (remaining in word 2), then end_enrol (id in word 2).
			 * ident:N — N touches, identify each (id, score in words 2..4). */
			int en = a[0] == 'e', max = atoi(a + 6);
			for (int k = 1; k <= max; k++) {
				cmd(10, 3, 0x1000, NULL, 0);
				printf("%s %d: touch the sensor...\n", en ? "enrol" : "identify", k);
				fflush(stdout);
				if (wait_irq(600000) < 0)
					return 3;
				char dn[64];
				snprintf(dn, sizeof dn, "%s%02d", en ? "e" : "i", k);
				spi_dump = dump_all ? dn : NULL;
				spi_dump_n = 0;
				int cs = cmd(10, 4, 0x1000, NULL, 0);
				spi_dump = NULL;
				if (cs != 0) {
					printf("  capture status %d, again\n", cs);
				} else if (en) {
					int st = cmd(11, 2, 0x1000, NULL, 0);
					uint32_t rem = ((uint32_t *)cmdbuf)[2];
					printf("  enrol status %d, remaining %u\n", st, rem);
					if (st >= 0 && rem == 0) {
						fflush(stdout);
						break;
					}
				} else {
					int st = cmd(11, 4, 0x1000, NULL, 0);
					uint32_t *w = (uint32_t *)cmdbuf;
					printf("  identify status %d: id %u, %u, %u\n", st, w[2], w[3], w[4]);
				}
				fflush(stdout);
				int ov = verbose, t;
				verbose = 0;
				for (t = 0; t < 10000; t += 100) {
					if (cmd(10, 1, 0x1000, NULL, 0) != 0)
						break;
					msleep(100);
				}
				verbose = ov;
				printf("  lifted (%d ms)\n", t);
			}
			if (en) {
				int st = cmd(11, 3, 0x1000, NULL, 0);
				printf("end_enrol status %d, finger id %u\n", st, ((uint32_t *)cmdbuf)[2]);
			}
			fflush(stdout);
		} else if (!strncmp(a, "fcap:", 5)) {
			/* arm finger detection, wait for touch, capture (no debug dump) */
			cmd(10, 3, 0x1000, NULL, 0);
			printf("touch the sensor...\n");
			fflush(stdout);
			int t = wait_irq(atoi(a + 5));
			printf("irq: %s (%d ms)\n", t < 0 ? "timeout" : "high", t);
			if (t < 0)
				return 3;
			printf("capture status %d\n", cmd(10, 4, 0x1000, NULL, 0));
			fflush(stdout);
		} else if (!strncmp(a, "up:", 3)) {
			/* wait until the finger is lifted: presence query (sub 1)
			 * gives 0 while a finger is on the sensor */
			int ms = atoi(a + 3), t;
			int ov = verbose;
			verbose = 0;
			for (t = 0; t < ms; t += 100) {
				if (cmd(10, 1, 0x1000, NULL, 0) != 0)
					break;
				msleep(100);
			}
			verbose = ov;
			printf("finger lifted after %d ms\n", t);
			fflush(stdout);
		} else if (!strncmp(a, "cap:", 4)) {
			/* arm finger-down detection, wait, capture, save PGM */
			int ms = atoi(a + 4);
			char *file = strchr(a + 4, ':');
			cmd(10, 3, 0x1000, NULL, 0);
			printf("touch the sensor (%d ms)...\n", ms);
			fflush(stdout);
			int t = wait_irq(ms);
			printf("irq: %s (%d ms)\n", t < 0 ? "timeout" : "high", t);
			if (t < 0)
				continue;
			spi_dump = file ? file + 1 : NULL;
			spi_dump_n = 0;
			int st = cmd(10, 4, 0x1000, NULL, 0);
			spi_dump = NULL;
			uint32_t size;
			if (retrieve(0, &size) == 0 && file) {
				char raw[512];
				snprintf(raw, sizeof raw, "%s.raw", file + 1);
				FILE *f = fopen(raw, "wb");
				if (f) { fwrite(cmdbuf + 16, 1, size, f); fclose(f); }
				save_pgm(cmdbuf + 16, size, file + 1);
			}
			printf("capture status %d\n", st);
			fflush(stdout);
		} else if (!strncmp(a, "r:", 2)) {
			/* raw size (6:4), then retrieve (6:1) TYPE */
			uint32_t type = strtoul(a + 2, NULL, 0);
			char *file = strchr(a + 2, ':');
			cmd(6, 4, 0x70, NULL, 0);
			uint32_t size = ((uint32_t *)cmdbuf)[2];
			if (!file || !size || size > sizeof cmdbuf - 16) {
				fprintf(stderr, "raw size %u\n", size);
				continue;
			}
			uint32_t args[2] = { type, size };
			cmd(6, 1, size + 16, args, 2);
			FILE *f = fopen(file + 1, "wb");
			if (f) { fwrite(cmdbuf + 16, 1, size, f); fclose(f); printf("saved %u bytes to %s\n", size, file + 1); }
		} else {
			fprintf(stderr, "unknown step %s\n", a);
			return 2;
		}
	}
	return 0;
}
#endif /* FPC_NO_MAIN */
