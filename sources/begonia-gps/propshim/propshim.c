// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * propshim: tiny replacement of bionic's system-property API for running
 * stock vendor daemons (32-bit bionic) in a chroot without Android init.
 * LD_PRELOAD it; values come from /vendor/etc/props.txt (name=value lines),
 * __system_property_set updates the in-process table. No libc dependency.
 */
typedef unsigned int u32;
#define PROP_NAME_MAX 96
#define PROP_VALUE_MAX 92
#define NPROPS 256
struct prop_info { char name[PROP_NAME_MAX]; char value[PROP_VALUE_MAX]; volatile u32 serial; };
static struct prop_info tab[NPROPS];
static volatile int nprops, loaded;
static volatile u32 area_serial = 1;

static long sc3(long n, long a, long b, long c)
{
	register long r7 asm("r7") = n; register long r0 asm("r0") = a;
	register long r1 asm("r1") = b; register long r2 asm("r2") = c;
	asm volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2) : "memory");
	return r0;
}
#define SYS_read 3
#define SYS_open 5
#define SYS_close 6
#define SYS_nanosleep 162

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static void scpy(char *d, const char *s, int max) { int i = 0; for (; i < max - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; }

static struct prop_info *lookup(const char *name)
{
	for (int i = 0; i < nprops; i++) if (seq(tab[i].name, name)) return &tab[i];
	return 0;
}
static struct prop_info *put(const char *name, const char *value)
{
	struct prop_info *p = lookup(name);
	if (!p) { if (nprops >= NPROPS) return 0; p = &tab[nprops]; scpy(p->name, name, PROP_NAME_MAX); nprops++; }
	scpy(p->value, value, PROP_VALUE_MAX); p->serial += 2; area_serial++;
	return p;
}
static void load(void)
{
	static char buf[16384];
	if (loaded) return;
	loaded = 1;
	long fd = sc3(SYS_open, (long)"/vendor/etc/props.txt", 0, 0), n = 0, r;
	if (fd < 0) return;
	while (n < (long)sizeof(buf) - 1 && (r = sc3(SYS_read, fd, (long)buf + n, sizeof(buf) - 1 - n)) > 0) n += r;
	sc3(SYS_close, fd, 0, 0);
	buf[n] = 0;
	for (char *l = buf; *l; ) {
		char *e = l; while (*e && *e != '\n') e++;
		char nl = *e; *e = 0;
		if (*l && *l != '#') { char *eq = l; while (*eq && *eq != '=') eq++; if (*eq) { *eq = 0; put(l, eq + 1); } }
		if (!nl) break; l = e + 1;
	}
}
__attribute__((constructor)) static void init(void) { load(); }

#define API __attribute__((visibility("default")))
API const struct prop_info *__system_property_find(const char *name) { load(); return lookup(name); }
API int __system_property_read(const struct prop_info *pi, char *name, char *value)
{ if (name) scpy(name, pi->name, PROP_NAME_MAX); scpy(value, pi->value, PROP_VALUE_MAX); return slen(pi->value); }
API void __system_property_read_callback(const struct prop_info *pi,
	void (*cb)(void *, const char *, const char *, u32), void *cookie)
{ cb(cookie, pi->name, pi->value, pi->serial); }
API int __system_property_get(const char *name, char *value)
{ const struct prop_info *p = __system_property_find(name); if (!p) { value[0] = 0; return 0; } return __system_property_read(p, 0, value); }
API int __system_property_set(const char *name, const char *value) { load(); return put(name, value) ? 0 : -1; }
API u32 __system_property_serial(const struct prop_info *pi) { return pi->serial; }
API u32 __system_property_area_serial(void) { return area_serial; }
API int __system_property_foreach(void (*fn)(const struct prop_info *, void *), void *cookie)
{ load(); for (int i = 0; i < nprops; i++) fn(&tab[i], cookie); return 0; }
API int __system_property_wait(const struct prop_info *pi, u32 old, u32 *newp, const void *ts)
{
	/* poll every 50 ms; ts (timespec*) NULL = forever; only coarse timeout handling */
	long ms = -1; struct { long s, ns; } d = { 0, 50000000 };
	if (ts) { const long *t = ts; ms = t[0] * 1000 + t[1] / 1000000; }
	for (;;) {
		u32 cur = pi ? pi->serial : area_serial;
		if (cur != old) { if (newp) *newp = cur; return 1; }
		if (ms >= 0) { if (ms <= 0) return 0; ms -= 50; }
		sc3(SYS_nanosleep, (long)&d, 0, 0);
	}
}
