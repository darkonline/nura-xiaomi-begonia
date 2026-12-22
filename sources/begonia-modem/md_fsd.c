// SPDX-License-Identifier: GPL-2.0
/*
 * md_fsd - open replacement for MediaTek's ccci_fsd (modem file-system daemon)
 *
 * The modem keeps its NVRAM as files on the AP and reaches them with FAT-like
 * calls (FS_Open, FS_Read, ...) carried over CCCI channel "ccci_fs".  The wire
 * format was recovered from the stock 32-bit ccci_fsd (see NOTES-modem.md):
 *
 *   packet  = ccci_header (16 bytes) + op_id (u32) + payload
 *   payload = count (u32), then count x { len (u32), data padded to 4 }
 *   ccci_header.data[0] bit 31: more fragments follow; every fragment repeats
 *   the 16-byte header and the op_id, the payload continues after them.
 *   A reply carries op_id | 0xffff0000; at most 0xd80 payload bytes per
 *   fragment.  Return values are MTK FS error codes (0 / negative).
 *
 * Drive letters map to directories under the root given with -r:
 *   Z X Y W V U T S R Q  ->  <root>/Z ... <root>/Q
 * (stock: Z=nvdata/md X=protect_f/md Y=protect_s/md W=/vendor/firmware
 *  V=nvdata/md_cmn U=/data/vendor/mdlpm T=/vendor/etc/mdota S=nvcfg
 *  R=/vendor/etc/md Q=/data/vendor_de/md).
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <time.h>
#include <unistd.h>

#define FS_BUF_SIZE	0x4000
#define FRAG_PAYLOAD	0xd80
#define HDR_LEN		16
#define RESP_ID		0xffff0000u
#define MORE_BIT	0x80000000u

/* MTK FS error codes */
#define FS_NO_ERROR		0
#define FS_PARAM_ERROR		(-2)
#define FS_INVALID_FILENAME	(-3)
#define FS_DRIVE_NOT_FOUND	(-4)
#define FS_TOO_MANY_FILES	(-5)
#define FS_NO_MORE_FILES	(-6)
#define FS_FILE_NOT_FOUND	(-9)
#define FS_INVALID_FILE_HANDLE	(-10)
#define FS_UNSUPPORTED_DRIVER_FUNCTION (-12)
#define FS_ACCESS_DENIED	(-16)
#define FS_GENERAL_FAILURE	(-18)
#define FS_PATH_NOT_FOUND	(-19)
#define FS_DISK_FULL		(-22)
#define FS_FILE_EXISTS		(-36)
#define FS_PATH_OVER_LEN	(-49)

/* FS_Open flags */
#define FS_READ_ONLY		0x00000100
#define FS_OPEN_DIR		0x00000800
#define FS_CREATE		0x00010000
#define FS_CREATE_ALWAYS	0x00020000

/* attributes */
#define FS_ATTR_READ_ONLY	0x01
#define FS_ATTR_DIR		0x10
#define FS_ATTR_ARCHIVE		0x20

enum {
	OP_OPEN = 0x1001, OP_SEEK, OP_READ, OP_WRITE, OP_CLOSE, OP_CLOSEALL,
	OP_CREATEDIR, OP_REMOVEDIR, OP_GETFILESIZE, OP_GETFOLDERSIZE, OP_RENAME,
	OP_MOVE, OP_COUNT, OP_GETDISKINFO, OP_DELETE, OP_GETATTRIBUTES,
	OP_OPENHINT, OP_FINDFIRST, OP_FINDNEXT, OP_FINDCLOSE, OP_1015, OP_1016,
	OP_XDELETE, OP_XDELETE2, OP_GETDRIVE, OP_GETDRIVE2, OP_GETCLUSTERSIZE,
	OP_101C, OP_OTPWRITE, OP_OTPREAD, OP_OTPQUERYLEN, OP_OTPLOCK,
	OP_RESTORE, OP_1022, OP_GETFILEDETAIL, OP_1024, OP_GETFILEDETAIL2,
};

static const char drive_letters[] = "ZXYWVUTSRQ";
static const char *root = "/var/lib/begonia-modem/fs";
static int verbose = 1;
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

/* ---- handles ---- */
#define MAX_HANDLES 128
struct handle {
	int used;
	int fd;			/* file */
	DIR *dir;		/* find */
	char dirpath[PATH_MAX];
	char pattern[256];
	unsigned char attr, attrmask;
	char path[PATH_MAX];
};
static struct handle handles[MAX_HANDLES];

static int handle_alloc(void)
{
	for (int i = 0; i < MAX_HANDLES; i++)
		if (!handles[i].used) {
			memset(&handles[i], 0, sizeof(handles[i]));
			handles[i].used = 1;
			handles[i].fd = -1;
			return i + 1;	/* MD handles are > 0 */
		}
	return FS_TOO_MANY_FILES;
}

static struct handle *handle_get(uint32_t h)
{
	if (h < 1 || h > MAX_HANDLES || !handles[h - 1].used)
		return NULL;
	return &handles[h - 1];
}

static void handle_free(struct handle *hd)
{
	if (hd->fd >= 0)
		close(hd->fd);
	if (hd->dir)
		closedir(hd->dir);
	hd->used = 0;
}

static int errno_to_fs(int e)
{
	switch (e) {
	case EMFILE: return FS_TOO_MANY_FILES;
	case EACCES: case EPERM: case EROFS: return FS_ACCESS_DENIED;
	case ENOENT: return FS_FILE_NOT_FOUND;
	case EEXIST: return FS_FILE_EXISTS;
	case ENOSPC: return FS_DISK_FULL;
	case ENOTDIR: return FS_PATH_NOT_FOUND;
	default: return FS_GENERAL_FAILURE;
	}
}

/* ---- paths ---- */

/* UCS-2 (little endian, NUL-terminated or len-limited) -> ASCII */
static int ucs2_to_ascii(const uint8_t *s, uint32_t len, char *out, size_t outsz)
{
	size_t n = 0;

	for (uint32_t i = 0; i + 2 <= len; i += 2) {
		uint16_t c = s[i] | (s[i + 1] << 8);

		if (!c)
			break;
		if (n + 1 >= outsz)
			return -1;
		out[n++] = c < 0x80 ? (char)c : '?';
	}
	out[n] = 0;
	return (int)n;
}

/* resolve one component case-insensitively inside dir; returns 0 if found */
static int ci_lookup(const char *dir, const char *name, char *found, size_t sz)
{
	DIR *d = opendir(dir);
	struct dirent *de;
	int ret = -1;

	if (!d)
		return -1;
	while ((de = readdir(d))) {
		if (!strcasecmp(de->d_name, name)) {
			snprintf(found, sz, "%s", de->d_name);
			ret = 0;
			break;
		}
	}
	closedir(d);
	return ret;
}

/*
 * "Z:\NVRAM\NVD_DATA\FILE" -> "<root>/Z/NVRAM/NVD_DATA/FILE".  Components are
 * matched case-insensitively if the exact name does not exist (the modem
 * expects FAT semantics).  The last component may be missing (create).
 */
static int map_path(const uint8_t *ucs, uint32_t len, char *out, size_t outsz,
		    char *dos, size_t dossz)
{
	char tmp[1024], *p, *save = NULL, *comp;
	size_t n;

	if (ucs2_to_ascii(ucs, len, tmp, sizeof(tmp)) < 0)
		return FS_PATH_OVER_LEN;
	if (dos)
		snprintf(dos, dossz, "%s", tmp);
	if (strlen(tmp) < 2 || tmp[1] != ':')
		return FS_INVALID_FILENAME;
	if (!strchr(drive_letters, toupper((unsigned char)tmp[0])))
		return FS_ACCESS_DENIED;	/* stock: unknown drive -> -16 */

	n = snprintf(out, outsz, "%s/%c", root, toupper((unsigned char)tmp[0]));
	p = tmp + 2;
	for (comp = strtok_r(p, "\\/", &save); comp; comp = strtok_r(NULL, "\\/", &save)) {
		char cand[PATH_MAX], real[NAME_MAX + 1];

		if (!strcmp(comp, ".") || !*comp)
			continue;
		if (!strcmp(comp, ".."))
			return FS_INVALID_FILENAME;
		snprintf(cand, sizeof(cand), "%s/%s", out, comp);
		if (access(cand, F_OK) && !ci_lookup(out, comp, real, sizeof(real)))
			comp = real;
		n = snprintf(out + strlen(out), outsz - strlen(out), "/%s", comp);
		if (strlen(out) >= outsz - 1)
			return FS_PATH_OVER_LEN;
	}
	(void)n;
	return 0;
}

/* ---- packets ---- */
struct pkt {
	uint32_t len;
	uint8_t *data;
};

static uint8_t rxbuf[FS_BUF_SIZE + 0x400];
static uint32_t rxlen;
static uint8_t txpay[FS_BUF_SIZE + 0x400];

static uint32_t rd32(const uint8_t *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wr32(uint8_t *p, uint32_t v)
{
	p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}

static int fsfd = -1;
static uint8_t req_hdr[HDR_LEN];

static int send_reply(uint32_t op, struct pkt *out, int nout)
{
	uint32_t pos = 0, off = 0;
	uint8_t frag[HDR_LEN + 4 + FRAG_PAYLOAD];

	wr32(txpay, nout);
	pos = 4;
	for (int i = 0; i < nout; i++) {
		uint32_t al = (out[i].len + 3) & ~3u;

		if (pos + 4 + al > sizeof(txpay)) {
			lg("reply too big (op %#x)\n", op);
			return -1;
		}
		wr32(txpay + pos, out[i].len);
		memset(txpay + pos + 4, 0, al);
		if (out[i].len)
			memcpy(txpay + pos + 4, out[i].data, out[i].len);
		pos += 4 + al;
	}

	do {
		uint32_t chunk = pos - off > FRAG_PAYLOAD ? FRAG_PAYLOAD : pos - off;
		int more = off + chunk < pos;
		ssize_t w;

		memcpy(frag, req_hdr, HDR_LEN);
		wr32(frag, (rd32(req_hdr) & ~MORE_BIT) | (more ? MORE_BIT : 0));
		wr32(frag + 4, HDR_LEN + 4 + chunk);
		wr32(frag + HDR_LEN, op | RESP_ID);
		memcpy(frag + HDR_LEN + 4, txpay + off, chunk);
		w = write(fsfd, frag, HDR_LEN + 4 + chunk);
		if (w != (ssize_t)(HDR_LEN + 4 + chunk)) {
			lg("write ccci_fs: %zd (%s)\n", w, strerror(errno));
			return -1;
		}
		off += chunk;
	} while (off < pos);
	return 0;
}

/* ---- FS_DOSDirEntry (52 bytes) ---- */
struct __attribute__((packed)) dos_entry {
	char name[8];
	char ext[3];
	uint8_t attr;
	uint8_t nt_reserved;
	uint8_t ctime_tenth;
	uint32_t cdatetime;
	uint16_t adate;
	uint16_t cluster_hi;
	uint32_t datetime;
	uint16_t cluster;
	uint32_t size;
	uint32_t cluster2, index, stamp, drive, serial;
};

static uint32_t dos_datetime(time_t t)
{
	struct tm tm;

	localtime_r(&t, &tm);
	if (tm.tm_year < 80)
		return (1 << 21) | (1 << 16);	/* 1980-01-01 */
	return (uint32_t)(tm.tm_sec / 2) | tm.tm_min << 5 | tm.tm_hour << 11 |
	       tm.tm_mday << 16 | (tm.tm_mon + 1) << 21 | (uint32_t)(tm.tm_year - 80) << 25;
}

static uint8_t mode_attr(const char *path, const struct stat *st)
{
	uint8_t a = 0;

	if (S_ISDIR(st->st_mode))
		a |= FS_ATTR_DIR;
	else
		a |= FS_ATTR_ARCHIVE;
	if (access(path, W_OK))
		a |= FS_ATTR_READ_ONLY;
	return a;
}

static void fill_entry(struct dos_entry *e, const char *name, const char *path,
		       const struct stat *st, char drive)
{
	const char *dot = strrchr(name, '.');
	size_t bl = dot && dot != name ? (size_t)(dot - name) : strlen(name);

	memset(e, 0, sizeof(*e));
	memset(e->name, ' ', 8);
	memset(e->ext, ' ', 3);
	for (size_t i = 0; i < bl && i < 8; i++)
		e->name[i] = toupper((unsigned char)name[i]);
	if (dot && dot != name)
		for (size_t i = 0; i < 3 && dot[1 + i]; i++)
			e->ext[i] = toupper((unsigned char)dot[1 + i]);
	e->attr = mode_attr(path, st);
	e->cdatetime = e->datetime = dos_datetime(st->st_mtime);
	e->adate = e->datetime >> 16;
	e->size = S_ISDIR(st->st_mode) ? 0 : (uint32_t)st->st_size;
	e->drive = (uint8_t)drive;
}

/* name buffer for find replies: UCS-2 */
static uint8_t namebuf[2 * 260 + 2];

static uint32_t put_ucs2(const char *s, uint32_t maxchars)
{
	uint32_t n = 0;

	while (s[n] && n + 1 < maxchars && n < 260) {
		namebuf[2 * n] = (uint8_t)s[n];
		namebuf[2 * n + 1] = 0;
		n++;
	}
	namebuf[2 * n] = namebuf[2 * n + 1] = 0;
	return n;
}

/* advance a find handle; returns 0 and fills entry/name, or FS_NO_MORE_FILES */
static int find_step(struct handle *hd, struct dos_entry *e, uint32_t maxchars, uint32_t *nlen)
{
	struct dirent *de;

	while ((de = readdir(hd->dir))) {
		char full[PATH_MAX];
		struct stat st;
		uint8_t a;

		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
			continue;
		if (fnmatch(hd->pattern, de->d_name, FNM_CASEFOLD))
			continue;
		snprintf(full, sizeof(full), "%s/%s", hd->dirpath, de->d_name);
		if (stat(full, &st))
			continue;
		a = mode_attr(full, &st);
		/* attrmask: attributes that must match attr */
		if ((a & hd->attrmask) != (hd->attr & hd->attrmask))
			continue;
		fill_entry(e, de->d_name, full, &st, hd->path[0]);
		*nlen = put_ucs2(de->d_name, maxchars);
		return 0;
	}
	return FS_NO_MORE_FILES;
}

static int32_t do_count_files(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *de;
	int32_t n = 0;

	if (!d)
		return errno_to_fs(errno);
	while ((de = readdir(d)))
		if (strcmp(de->d_name, ".") && strcmp(de->d_name, ".."))
			n++;
	closedir(d);
	return n;
}

static int rm_rf(const char *path)
{
	struct stat st;

	if (lstat(path, &st))
		return -1;
	if (S_ISDIR(st.st_mode)) {
		DIR *d = opendir(path);
		struct dirent *de;

		if (!d)
			return -1;
		while ((de = readdir(d))) {
			char sub[PATH_MAX];

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			snprintf(sub, sizeof(sub), "%s/%s", path, de->d_name);
			rm_rf(sub);
		}
		closedir(d);
		return rmdir(path);
	}
	return unlink(path);
}

/* ---- dispatcher ---- */
static void handle_request(void)
{
	uint32_t op = rd32(rxbuf + HDR_LEN);
	uint8_t *pl = rxbuf + HDR_LEN + 4, *end = rxbuf + rxlen;
	struct pkt in[16], out[4];
	uint32_t cnt, nin = 0;
	int32_t ret = FS_GENERAL_FAILURE, v1 = 0;
	char path[PATH_MAX], path2[PATH_MAX], dos[512], dos2[512];
	static struct dos_entry ent;
	static uint8_t data[FS_BUF_SIZE];
	int nout = 1;

	memcpy(req_hdr, rxbuf, HDR_LEN);
	if (pl + 4 > end) {
		lg("short packet (%u bytes)\n", rxlen);
		return;
	}
	cnt = rd32(pl);
	pl += 4;
	for (nin = 0; nin < cnt && nin < 16; nin++) {
		if (pl + 4 > end)
			break;
		in[nin].len = rd32(pl);
		in[nin].data = pl + 4;
		pl += 4 + ((in[nin].len + 3) & ~3u);
		if (pl > end + 3)
			break;
	}
	if (nin != cnt) {
		lg("op %#x: bad packet (count %u, parsed %u, len %u)\n", op, cnt, nin, rxlen);
		ret = FS_PARAM_ERROR;
		goto reply;
	}
#define ARG32(i) (in[i].len >= 4 ? rd32(in[i].data) : 0)
#define NEED(n) do { if (nin < (n)) { ret = FS_PARAM_ERROR; goto reply; } } while (0)
#define MAP(i, p, d) do { ret = map_path(in[i].data, in[i].len, p, sizeof(p), d, sizeof(d)); \
			  if (ret) goto reply; } while (0)

	out[0].len = 4;
	out[0].data = (uint8_t *)&ret;

	switch (op) {
	case OP_OPEN:
	case OP_OPENHINT: {
		uint32_t fl;
		int of, h, fd;
		struct stat st;

		NEED(2);
		fl = ARG32(1);
		MAP(0, path, dos);
		if (fl & FS_CREATE_ALWAYS)
			of = O_RDWR | O_CREAT | O_TRUNC;
		else if (fl & FS_CREATE)
			of = O_RDWR | O_CREAT;
		else
			of = (fl & FS_READ_ONLY) ? O_RDONLY : O_RDWR;
		if (!stat(path, &st) && S_ISDIR(st.st_mode) && !(fl & FS_OPEN_DIR)) {
			ret = FS_FILE_NOT_FOUND;
			break;
		}
		h = handle_alloc();
		if (h < 0) {
			ret = h;
			break;
		}
		fd = open(path, of | O_CLOEXEC, 0660);
		if (fd < 0 && errno == EACCES && (of & O_ACCMODE) == O_RDWR && !(of & O_CREAT))
			fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd < 0) {
			ret = errno_to_fs(errno);
			handle_free(handle_get(h));
			break;
		}
		handle_get(h)->fd = fd;
		snprintf(handle_get(h)->path, sizeof(handle_get(h)->path), "%s", dos);
		ret = h;
		break;
	}
	case OP_SEEK: {
		struct handle *hd;
		off_t r;

		NEED(3);
		hd = handle_get(ARG32(0));
		if (!hd || hd->fd < 0) {
			ret = FS_INVALID_FILE_HANDLE;
			break;
		}
		r = lseek(hd->fd, (int32_t)ARG32(1), (int)ARG32(2));
		ret = r < 0 ? errno_to_fs(errno) : (int32_t)r;
		break;
	}
	case OP_READ: {
		struct handle *hd;
		uint32_t want;
		ssize_t r;

		NEED(2);
		hd = handle_get(ARG32(0));
		want = ARG32(1);
		if (want > sizeof(data) - 64)
			want = sizeof(data) - 64;
		if (!hd || hd->fd < 0) {
			ret = FS_INVALID_FILE_HANDLE;
			r = 0;
		} else {
			r = read(hd->fd, data, want);
			ret = r < 0 ? errno_to_fs(errno) : 0;
			if (r < 0)
				r = 0;
		}
		v1 = (int32_t)r;
		out[1].len = 4;
		out[1].data = (uint8_t *)&v1;
		out[2].len = (uint32_t)r;
		out[2].data = data;
		nout = 3;
		break;
	}
	case OP_WRITE: {
		struct handle *hd;
		uint32_t n;
		ssize_t w = 0;

		NEED(3);
		hd = handle_get(ARG32(0));
		n = ARG32(2);
		if (n > in[1].len)
			n = in[1].len;
		if (!hd || hd->fd < 0) {
			ret = FS_INVALID_FILE_HANDLE;
		} else {
			w = write(hd->fd, in[1].data, n);
			ret = w < 0 ? errno_to_fs(errno) : 0;
			if (w < 0)
				w = 0;
		}
		v1 = (int32_t)w;
		out[1].len = 4;
		out[1].data = (uint8_t *)&v1;
		nout = 2;
		break;
	}
	case OP_CLOSE:
	case OP_FINDCLOSE: {
		struct handle *hd;

		NEED(1);
		hd = handle_get(ARG32(0));
		if (!hd) {
			ret = FS_INVALID_FILE_HANDLE;
			break;
		}
		if (hd->fd >= 0)
			fsync(hd->fd);
		handle_free(hd);
		ret = 0;
		break;
	}
	case OP_CLOSEALL:
		for (int i = 0; i < MAX_HANDLES; i++)
			if (handles[i].used)
				handle_free(&handles[i]);
		ret = 0;
		break;
	case OP_CREATEDIR:
		NEED(1);
		MAP(0, path, dos);
		ret = mkdir(path, 0770) ? errno_to_fs(errno) : 0;
		break;
	case OP_REMOVEDIR:
		NEED(1);
		MAP(0, path, dos);
		ret = rmdir(path) ? errno_to_fs(errno) : 0;
		break;
	case OP_GETFILESIZE: {
		struct handle *hd;
		struct stat st;

		NEED(1);
		hd = handle_get(ARG32(0));
		if (!hd || hd->fd < 0 || fstat(hd->fd, &st)) {
			ret = FS_INVALID_FILE_HANDLE;
		} else {
			ret = 0;
			v1 = (int32_t)st.st_size;
		}
		out[1].len = 4;
		out[1].data = (uint8_t *)&v1;
		nout = 2;
		break;
	}
	case OP_RENAME:
		NEED(2);
		MAP(0, path, dos);
		MAP(1, path2, dos2);
		ret = rename(path, path2) ? errno_to_fs(errno) : 0;
		break;
	case OP_COUNT:
		NEED(1);
		MAP(0, path, dos);
		ret = do_count_files(path);
		break;
	case OP_GETDISKINFO: {
		static uint8_t di[84];
		struct statfs sf;
		char rz[PATH_MAX];

		snprintf(rz, sizeof(rz), "%s/Z", root);
		memset(di, 0, sizeof(di));
		if (statfs(rz, &sf)) {
			ret = -1;
		} else {
			/* as stock: BytesPerSector 512, SectorsPerCluster bsize/512,
			 * TotalClusters f_blocks, FreeClusters 512 */
			wr32(di + 48, 512);
			wr32(di + 52, (uint32_t)sf.f_bsize >> 9);
			wr32(di + 56, (uint32_t)sf.f_blocks);
			wr32(di + 64, 512);
			ret = 0;
		}
		out[1].len = sizeof(di);
		out[1].data = di;
		nout = 2;
		break;
	}
	case OP_DELETE:
		NEED(1);
		MAP(0, path, dos);
		ret = unlink(path) ? errno_to_fs(errno) : 0;
		break;
	case OP_GETATTRIBUTES: {
		struct stat st;

		NEED(1);
		MAP(0, path, dos);
		ret = stat(path, &st) ? errno_to_fs(errno) : mode_attr(path, &st);
		break;
	}
	case OP_FINDFIRST: {
		uint32_t maxc, nlen = 0;
		struct handle *hd;
		char *slash;
		int h;

		NEED(4);
		maxc = ARG32(3);
		MAP(0, path, dos);
		slash = strrchr(path, '/');
		h = handle_alloc();
		if (h < 0) {
			ret = h;
			goto find_reply;
		}
		hd = handle_get(h);
		*slash = 0;
		snprintf(hd->dirpath, sizeof(hd->dirpath), "%s", path);
		snprintf(hd->pattern, sizeof(hd->pattern), "%s", slash + 1);
		if (!strcmp(hd->pattern, "*.*"))
			strcpy(hd->pattern, "*");
		hd->attr = in[1].len ? in[1].data[0] : 0;
		hd->attrmask = in[2].len ? in[2].data[0] : 0;
		snprintf(hd->path, sizeof(hd->path), "%s", dos);
		hd->dir = opendir(hd->dirpath);
		if (!hd->dir) {
			ret = errno == ENOENT ? FS_PATH_NOT_FOUND : errno_to_fs(errno);
			handle_free(hd);
			goto find_reply;
		}
		ret = find_step(hd, &ent, maxc, &nlen);
		if (ret) {
			handle_free(hd);
			ret = FS_NO_MORE_FILES;
		} else {
			ret = h;
		}
find_reply:
		memset(&ent, 0, ret < 0 ? sizeof(ent) : 0);
		out[1].len = sizeof(ent);
		out[1].data = (uint8_t *)&ent;
		out[2].len = ret < 0 ? 0 : 2 * nlen + 2;
		out[2].data = namebuf;
		nout = 3;
		break;
	}
	case OP_FINDNEXT: {
		struct handle *hd;
		uint32_t nlen = 0;

		NEED(2);
		hd = handle_get(ARG32(0));
		if (!hd || !hd->dir)
			ret = FS_INVALID_FILE_HANDLE;
		else
			ret = find_step(hd, &ent, ARG32(1), &nlen);
		if (ret)
			memset(&ent, 0, sizeof(ent));
		out[1].len = sizeof(ent);
		out[1].data = (uint8_t *)&ent;
		out[2].len = ret ? 0 : 2 * nlen + 2;
		out[2].data = namebuf;
		nout = 3;
		break;
	}
	case OP_1015:	/* stock: reply 0 */
	case OP_GETDRIVE:	/* 0x1019 "CDF": stock stub, reply 0 */
	case OP_101C:	/* "SDF": stock stub, reply 0 */
		ret = 0;
		break;
	case OP_1016:	/* stock: reply 1 */
		ret = 1;
		break;
	case OP_XDELETE:	/* 0x1017 */
		if (!nin) {
			ret = 0;
			break;
		}
		/* fallthrough */
	case OP_XDELETE2:
		NEED(1);
		MAP(0, path, dos);
		ret = rm_rf(path) ? errno_to_fs(errno) : 0;
		break;
	case OP_1022: {
		/*
		 * Compound read ("cmpt_Read"): p0 path, p1 struct of 40 bytes
		 *  +0 map (1 open, 2 getsize, 4 seek, 8 read, 16 close)
		 *  +4 done map (out) +8 error (out) +12 open flags
		 *  +16 file size (out) +20 offset +24 whence +28 (AP buffer)
		 *  +32 length +36 bytes read (out)
		 * Reply: {done,err} (8), size (4), read (4), data.
		 */
		static uint8_t st[40];
		uint32_t map, done = 0, len;
		int32_t err = 0, fd = -1;
		ssize_t r = 0;
		struct stat sb;

		NEED(2);
		memset(st, 0, sizeof(st));
		memcpy(st, in[1].data, in[1].len < 40 ? in[1].len : 40);
		map = rd32(st);
		len = rd32(st + 32);
		if (len > sizeof(data) - 64)
			len = sizeof(data) - 64;
		ret = map_path(in[0].data, in[0].len, path, sizeof(path), dos, sizeof(dos));
		if (!(map & 1) || ret) {
			err = ret ? ret : FS_PARAM_ERROR;
			ret = -1;
			goto cmpt_out;
		}
		{
			uint32_t fl = rd32(st + 12);
			int of = (fl & FS_CREATE_ALWAYS) ? O_RDWR | O_CREAT | O_TRUNC :
				 (fl & FS_CREATE) ? O_RDWR | O_CREAT : O_RDONLY;

			fd = open(path, of | O_CLOEXEC, 0660);
		}
		if (fd < 0) {
			err = errno_to_fs(errno);
			ret = -1;
			goto cmpt_out;
		}
		done = 1;
		if (map & 2) {
			if (fstat(fd, &sb)) {
				err = errno_to_fs(errno); ret = -2; goto cmpt_close;
			}
			wr32(st + 16, (uint32_t)sb.st_size);
			done |= 2;
		}
		if (map & 4) {
			if (lseek(fd, (int32_t)rd32(st + 20), (int)rd32(st + 24)) < 0) {
				err = errno_to_fs(errno); ret = -3; goto cmpt_close;
			}
			done |= 4;
		}
		if (map & 8) {
			r = read(fd, data, len);
			if (r < 0) {
				err = errno_to_fs(errno); r = 0; ret = -4; goto cmpt_close;
			}
			done |= 8;
		}
		if (!(map & 16)) {
			ret = -6;	/* stock: "miss close flag" */
			goto cmpt_close;
		}
		close(fd);
		fd = -1;
		done |= 16;
		ret = 0;
cmpt_close:
		if (fd >= 0)
			close(fd);
cmpt_out:
		wr32(st + 4, done);
		wr32(st + 8, (uint32_t)err);
		wr32(st + 36, (uint32_t)r);
		v1 = (int32_t)r;
		snprintf(dos2, sizeof(dos2), "%s", dos);
		lg("cmpt_read %s map %#x off %d len %u -> done %#x err %d read %zd size %u\n",
		   dos2, map, (int32_t)rd32(st + 20), len, done, err, r, rd32(st + 16));
		out[0].len = 8;
		out[0].data = st + 4;
		out[1].len = 4;
		out[1].data = st + 16;
		out[2].len = 4;
		out[2].data = st + 36;
		out[3].len = (uint32_t)r;
		out[3].data = data;
		nout = 4;
		break;
	}
	case OP_GETFILEDETAIL:
	case OP_GETFILEDETAIL2: {
		/* reply: ret, {u64 mtime, u64 atime, u64 ctime} (stock layout) */
		static uint8_t det[24];
		struct stat sb;
		int rc;

		NEED(1);
		memset(det, 0, sizeof(det));
		if (op == OP_GETFILEDETAIL2) {
			ret = map_path(in[0].data, in[0].len, path, sizeof(path), dos, sizeof(dos));
			rc = ret ? -1 : stat(path, &sb);
		} else {
			struct handle *hd = handle_get(ARG32(0));

			ret = 0;
			rc = hd && hd->fd >= 0 ? fstat(hd->fd, &sb) : (errno = EBADF, -1);
		}
		if (!ret && rc)
			ret = errno == EBADF ? FS_INVALID_FILE_HANDLE : errno_to_fs(errno);
		if (!ret) {
			int64_t t;

			t = sb.st_mtime; memcpy(det, &t, 8);
			t = sb.st_atime; memcpy(det + 8, &t, 8);
			t = sb.st_ctime; memcpy(det + 16, &t, 8);
		}
		out[1].len = sizeof(det);
		out[1].data = det;
		nout = 2;
		break;
	}
	case OP_GETDRIVE2:	/* 0x101a GetDrive(type, serial, altmask) */
		ret = 'Z';
		break;
	case OP_GETCLUSTERSIZE:
		ret = 4096;
		break;
	default: {
		char hx[3 * 128 + 1];
		uint32_t n = rxlen - HDR_LEN - 4 > 128 ? 128 : rxlen - HDR_LEN - 4;

		for (uint32_t i = 0; i < n; i++)
			sprintf(hx + 3 * i, "%02x ", rxbuf[HDR_LEN + 4 + i]);
		hx[3 * n] = 0;
		lg("unsupported op %#x, payload: %s\n", op, hx);
		ret = FS_UNSUPPORTED_DRIVER_FUNCTION;
		break;
	}
	}
reply:
	if (verbose) {
		char a[96] = "";

		if (nin && in[0].len >= 4 && (in[0].len > 4 || op == OP_OPEN || op == OP_GETATTRIBUTES)) {
			char t[512];

			if (ucs2_to_ascii(in[0].data, in[0].len, t, sizeof(t)) > 1 && t[1] == ':')
				snprintf(a, sizeof(a), " %s", t);
		}
		if (!a[0] && nin)
			snprintf(a, sizeof(a), " %#x", ARG32(0));
		if (nin > 1 && op != OP_WRITE)
			snprintf(a + strlen(a), sizeof(a) - strlen(a), " %#x", ARG32(1));
		if (op == OP_READ || op == OP_WRITE || op == OP_GETFILESIZE)
			lg("op %#x%s -> %d (%d)\n", op, a, ret, v1);
		else
			lg("op %#x%s -> %d\n", op, a, ret);
	}
	send_reply(op, out, nout);
}

int main(int argc, char **argv)
{
	const char *dev = "/dev/ccci_fs";
	static uint8_t frag[FS_BUF_SIZE + 0x400];
	int opt;

	logf = stderr;
	while ((opt = getopt(argc, argv, "r:d:q")) != -1) {
		switch (opt) {
		case 'r': root = optarg; break;
		case 'd': dev = optarg; break;
		case 'q': verbose = 0; break;
		default:
			fprintf(stderr, "usage: %s [-r root] [-d dev] [-q]\n", argv[0]);
			return 2;
		}
	}
	fsfd = open(dev, O_RDWR | O_CLOEXEC);
	if (fsfd < 0) {
		lg("open %s: %s\n", dev, strerror(errno));
		return 1;
	}
	lg("md_fsd: %s, root %s\n", dev, root);
	rxlen = 0;
	for (;;) {
		ssize_t r = read(fsfd, frag, sizeof(frag));
		uint32_t more;

		if (r < 0) {
			if (errno == EINTR || errno == EAGAIN)
				continue;
			lg("read: %s\n", strerror(errno));
			usleep(100000);
			continue;
		}
		if (r < HDR_LEN + 4) {
			lg("runt fragment %zd\n", r);
			continue;
		}
		more = rd32(frag) & MORE_BIT;
		if (!rxlen) {
			memcpy(rxbuf, frag, r);
			rxlen = r;
		} else {
			uint32_t add = r - HDR_LEN - 4;

			if (rxlen + add > sizeof(rxbuf)) {
				lg("request too big, dropped\n");
				rxlen = 0;
				continue;
			}
			memcpy(rxbuf + rxlen, frag + HDR_LEN + 4, add);
			rxlen += add;
		}
		if (more)
			continue;
		handle_request();
		rxlen = 0;
	}
}
