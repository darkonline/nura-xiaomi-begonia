// SPDX-License-Identifier: GPL-2.0
/*
 * SCO audio for bt_bridge through the MediaTek BTCVSD path.
 *
 * With the stock PCM interface setting (vendor command 0xfc72) the CONNSYS
 * controller does not carry SCO audio over HCI: it exchanges the air data
 * with the AP through its SRAM, which mtk-btcvsd-snd exposes as the ALSA
 * PCM "BTCVSD" (hw:0,8 here).  Both directions run on its interrupt, every
 * 22.5 ms while a PCM is open:
 *   capture:  packets of 32 bytes = 30 bytes of air data + a 2 byte
 *             "valid" flag, 6 per interrupt
 *   playback: packets of 60 bytes of air data, 3 per interrupt
 * Narrow band (air mode CVSD): the air data are the CVSD bit stream, least
 * significant bit first; the stock Android HAL encodes and decodes it in
 * software.  Wide band (transparent air mode): the air data are the mSBC
 * packets as they are on the air, passed through.
 *
 * BlueZ and the kernel see a normal controller with SCO over HCI (voice
 * setting 0x0060: 16 bit linear PCM, 8 kHz): while a synchronous link is
 * up, its HCI SCO packets from the host are taken here instead of going to
 * the controller, and SCO packets are made from the BTCVSD capture.  The
 * host (PipeWire) is clocked by them, so both directions follow the
 * BTCVSD interrupt.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <sound/asound.h>

#include "cvsd.h"
#include "sco_bridge.h"

#define RX_PKT		32	/* BTCVSD capture packet: 30 data + 2 valid */
#define RX_DATA		30
#define RX_PERIOD	(6 * RX_PKT)	/* one interrupt */
#define TX_PERIOD	180		/* one interrupt, 3 packets of 60 */
#define HOST_PKT	48		/* SCO payload to the host (CVSD: 24 samples) */
#define MSBC_PKT	60		/* mSBC air packet */
#define TXQ		4096		/* host data queue (bytes) */

/* an mSBC frame of silence (from mtk-btcvsd), after the 2 byte H2 header */
static const uint8_t msbc_silence[MSBC_PKT - 2] = {
	0xad, 0x00, 0x00, 0xc5, 0x00, 0x00, 0x00, 0x00,
	0x77, 0x6d, 0xb6, 0xdd, 0xdb, 0x6d, 0xb7, 0x76, 0xdb, 0x6d,
	0xdd, 0xb6, 0xdb, 0x77, 0x6d, 0xb6, 0xdd, 0xdb, 0x6d, 0xb7,
	0x76, 0xdb, 0x6d, 0xdd, 0xb6, 0xdb, 0x77, 0x6d, 0xb6, 0xdd,
	0xdb, 0x6d, 0xb7, 0x76, 0xdb, 0x6d, 0xdd, 0xb6, 0xdb, 0x77,
	0x6d, 0xb6, 0xdd, 0xdb, 0x6d, 0xb7, 0x76, 0xdb, 0x6c, 0x00,
};
static const uint8_t h2_seq[4] = { 0x08, 0x38, 0xc8, 0xf8 };

/*
 * Without valid mSBC the headset drops the link within a second (the host
 * starts sending only once it decodes our capture): fill [from, TX_PERIOD)
 * with silence frames on 60 byte boundaries.
 */
static void msbc_fill(uint8_t *tx, size_t from, unsigned int *seq)
{
	size_t o = (from + MSBC_PKT - 1) / MSBC_PKT * MSBC_PKT;

	memset(tx + from, 0, o - from);
	for (; o + MSBC_PKT <= TX_PERIOD; o += MSBC_PKT) {
		tx[o] = 0x01;
		tx[o + 1] = h2_seq[(*seq)++ & 3];
		memcpy(tx + o + 2, msbc_silence, sizeof(msbc_silence));
	}
}

static int vhci_fd = -1;
static pthread_mutex_t *vhci_lock;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thr;
static int running;		/* audio thread started */
static volatile int stop_req;
static int sco_handle = -1;
static int wideband;

/* host -> air queue */
static uint8_t txq[TXQ];
static size_t txq_len;
static unsigned long txq_drop, txq_in;

/* --- minimal ALSA PCM through ioctls (the bridge is a static binary) --- */

static struct snd_mask *pmask(struct snd_pcm_hw_params *p, int n)
{
	return &p->masks[n - SNDRV_PCM_HW_PARAM_FIRST_MASK];
}

static struct snd_interval *pint(struct snd_pcm_hw_params *p, int n)
{
	return &p->intervals[n - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
}

static void hw_init(struct snd_pcm_hw_params *p)
{
	int n;

	memset(p, 0, sizeof(*p));
	for (n = SNDRV_PCM_HW_PARAM_FIRST_MASK; n <= SNDRV_PCM_HW_PARAM_LAST_MASK; n++)
		memset(pmask(p, n)->bits, 0xff, sizeof(pmask(p, n)->bits));
	for (n = SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; n <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL; n++) {
		pint(p, n)->min = 0;
		pint(p, n)->max = UINT_MAX;
	}
	p->rmask = ~0U;
	p->info = ~0U;
}

static void hw_mask(struct snd_pcm_hw_params *p, int n, unsigned int bit)
{
	struct snd_mask *m = pmask(p, n);

	memset(m->bits, 0, sizeof(m->bits));
	m->bits[bit >> 5] = 1U << (bit & 31);
}

static void hw_int(struct snd_pcm_hw_params *p, int n, unsigned int v)
{
	struct snd_interval *i = pint(p, n);

	i->min = i->max = v;
	i->integer = 1;
}

static int find_btcvsd(int *card, int *dev)
{
	FILE *f = fopen("/proc/asound/pcm", "r");
	char l[256];
	int found = 0;

	if (!f)
		return -1;
	while (fgets(l, sizeof(l), f))
		if (strstr(l, "BTCVSD") && sscanf(l, "%d-%d", card, dev) == 2) {
			found = 1;
			break;
		}
	fclose(f);
	return found ? 0 : -1;
}

static int pcm_open(int card, int dev, int capture, unsigned int period,
		    unsigned int periods)
{
	struct snd_pcm_hw_params hw;
	struct snd_pcm_sw_params sw;
	char path[64];
	int fd;

	snprintf(path, sizeof(path), "/dev/snd/pcmC%dD%d%c", card, dev,
		 capture ? 'c' : 'p');
	fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		fprintf(stderr, "bt_bridge: sco: %s: %s\n", path, strerror(errno));
		return -1;
	}
	hw_init(&hw);
	hw_mask(&hw, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
	hw_mask(&hw, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S16_LE);
	hw_mask(&hw, SNDRV_PCM_HW_PARAM_SUBFORMAT, SNDRV_PCM_SUBFORMAT_STD);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_SAMPLE_BITS, 16);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_FRAME_BITS, 16);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_CHANNELS, 1);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_RATE, 8000);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, period);
	hw_int(&hw, SNDRV_PCM_HW_PARAM_PERIODS, periods);
	if (ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &hw)) {
		fprintf(stderr, "bt_bridge: sco: %s hw_params: %s\n", path, strerror(errno));
		close(fd);
		return -1;
	}
	memset(&sw, 0, sizeof(sw));
	sw.tstamp_mode = SNDRV_PCM_TSTAMP_NONE;
	sw.period_step = 1;
	sw.avail_min = period;
	sw.start_threshold = period * periods * 2;	/* explicit START */
	sw.boundary = period * periods;
	while (sw.boundary * 2 <= (snd_pcm_uframes_t)LONG_MAX - period * periods)
		sw.boundary *= 2;
	sw.stop_threshold = sw.boundary;		/* keep running on xrun */
	if (ioctl(fd, SNDRV_PCM_IOCTL_SW_PARAMS, &sw) ||
	    ioctl(fd, SNDRV_PCM_IOCTL_PREPARE)) {
		fprintf(stderr, "bt_bridge: sco: %s sw_params/prepare: %s\n", path, strerror(errno));
		close(fd);
		return -1;
	}
	return fd;
}

static int pcm_xfer(int fd, int capture, void *buf, unsigned int frames)
{
	struct snd_xferi x = { .buf = buf, .frames = frames };

	if (ioctl(fd, capture ? SNDRV_PCM_IOCTL_READI_FRAMES :
		  SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x) < 0)
		return -errno;
	return x.result;
}

/* "BTCVSD Band": 0 NB, 1 WB */
static void set_band(int card, int wb)
{
	struct snd_ctl_elem_value v;
	char path[32];
	int fd;

	snprintf(path, sizeof(path), "/dev/snd/controlC%d", card);
	fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return;
	memset(&v, 0, sizeof(v));
	v.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
	strcpy((char *)v.id.name, "BTCVSD Band");
	v.value.enumerated.item[0] = wb;
	if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &v))
		fprintf(stderr, "bt_bridge: sco: set band: %s\n", strerror(errno));
	close(fd);
}

/* --- HCI side --- */

static void send_host(int handle, const uint8_t *d, size_t n)
{
	uint8_t p[4 + 255] = { 0x03, handle & 0xff, (handle >> 8) & 0x0f, n };

	memcpy(p + 4, d, n);
	pthread_mutex_lock(vhci_lock);
	if (write(vhci_fd, p, 4 + n) < 0 && errno != ENXIO)
		fprintf(stderr, "bt_bridge: sco: vhci write: %s\n", strerror(errno));
	pthread_mutex_unlock(vhci_lock);
}

/*
 * The host answers our SCO packets, so its data for an interrupt arrive
 * after we sent it the capture of that interrupt: play it one interrupt
 * later.  Draining starts once a full period is queued.
 */
static int tx_primed;

static size_t txq_take(uint8_t *d, size_t n)
{
	size_t k;

	pthread_mutex_lock(&lock);
	if (!tx_primed && txq_len >= n)
		tx_primed = 1;
	k = !tx_primed ? 0 : txq_len < n ? txq_len : n;
	memcpy(d, txq, k);
	memmove(txq, txq + k, txq_len - k);
	txq_len -= k;
	pthread_mutex_unlock(&lock);
	return k;
}

static void *audio_thread(void *arg)
{
	int handle = (int)(intptr_t)arg, wb = wideband;
	int card, dev, cap = -1, pb = -1, r;
	struct cvsd_state dec, enc;
	uint8_t rx[RX_PERIOD], tx[TX_PERIOD], acc[2 * MSBC_PKT + RX_PERIOD];
	int16_t pcm[TX_PERIOD], racc[HOST_PKT / 2 + RX_PERIOD];
	size_t alen = 0, rlen = 0;
	unsigned long periods = 0, invalid = 0, short_tx = 0;
	unsigned int seq = 0;
	/* debugging: BT_SCO_DUMP=<file> keeps the raw capture */
	FILE *dump = getenv("BT_SCO_DUMP") ? fopen(getenv("BT_SCO_DUMP"), "wb") : NULL;

	if (find_btcvsd(&card, &dev)) {
		fprintf(stderr, "bt_bridge: sco: no BTCVSD PCM\n");
		return NULL;
	}
	set_band(card, wb);
	cvsd_init(&dec);
	cvsd_init(&enc);
	cap = pcm_open(card, dev, 1, RX_PERIOD / 2, 8);
	pb = pcm_open(card, dev, 0, TX_PERIOD / 2, 6);
	if (cap < 0 || pb < 0)
		goto out;

	/* two interrupts of silence ahead, then both directions start */
	memset(tx, 0xaa, sizeof(tx));
	if (wb)
		msbc_fill(tx, 0, &seq);
	pcm_xfer(pb, 0, tx, TX_PERIOD / 2);
	if (wb)
		msbc_fill(tx, 0, &seq);
	pcm_xfer(pb, 0, tx, TX_PERIOD / 2);
	if (ioctl(pb, SNDRV_PCM_IOCTL_START) || ioctl(cap, SNDRV_PCM_IOCTL_START))
		fprintf(stderr, "bt_bridge: sco: start: %s\n", strerror(errno));
	fprintf(stderr, "bt_bridge: sco: handle 0x%03x %s, hw:%d,%d\n", handle,
		wb ? "mSBC" : "CVSD", card, dev);

	while (!stop_req) {
		struct pollfd pf = { .fd = cap, .events = POLLIN };

		if (poll(&pf, 1, 200) <= 0)	/* no interrupt: link gone? */
			continue;
		r = pcm_xfer(cap, 1, rx, RX_PERIOD / 2);
		if (r == -EPIPE || r == -ESTRPIPE) {
			ioctl(cap, SNDRV_PCM_IOCTL_PREPARE);
			ioctl(cap, SNDRV_PCM_IOCTL_START);
			continue;
		}
		if (r == 0 || r == -EAGAIN || r == -EINTR || r == -ETIME)
			continue;	/* missed interrupt: the driver gave up waiting */
		if (r < 0) {
			fprintf(stderr, "bt_bridge: sco: capture: %s\n", strerror(-r));
			break;
		}
		periods++;
		if (dump)
			fwrite(rx, 1, r * 2, dump);
		for (int i = 0; i < r * 2 / RX_PKT; i++) {
			const uint8_t *pk = rx + i * RX_PKT;

			if (!(pk[RX_DATA] | pk[RX_DATA + 1]))
				invalid++;
			if (wb) {
				memcpy(acc + alen, pk, RX_DATA);
				alen += RX_DATA;
			} else {
				cvsd_decode(&dec, pk, RX_DATA, racc + rlen, 0);
				rlen += RX_DATA;
			}
		}
		/* air -> host */
		if (wb) {
			size_t o = 0;

			for (; alen - o >= MSBC_PKT; o += MSBC_PKT)
				send_host(handle, acc + o, MSBC_PKT);
			memmove(acc, acc + o, alen - o);
			alen -= o;
		} else {
			size_t o = 0, ns = HOST_PKT / 2;

			for (; rlen - o >= ns; o += ns)
				send_host(handle, (uint8_t *)(racc + o), HOST_PKT);
			memmove(racc, racc + o, (rlen - o) * 2);
			rlen -= o;
		}
		/* host -> air: one interrupt worth each time */
		if (wb) {
			size_t k = txq_take(tx, TX_PERIOD);

			if (k < TX_PERIOD) {
				msbc_fill(tx, k, &seq);
				short_tx += tx_primed;
			}
		} else {
			size_t k = txq_take((uint8_t *)pcm, TX_PERIOD * 2);

			if (k < TX_PERIOD * 2) {
				memset((uint8_t *)pcm + k, 0, TX_PERIOD * 2 - k);
				short_tx += tx_primed;
			}
			cvsd_encode(&enc, pcm, TX_PERIOD, tx, 0);
		}
		r = pcm_xfer(pb, 0, tx, TX_PERIOD / 2);
		if (r == -EPIPE || r == -ESTRPIPE) {
			ioctl(pb, SNDRV_PCM_IOCTL_PREPARE);
			pcm_xfer(pb, 0, tx, TX_PERIOD / 2);
			ioctl(pb, SNDRV_PCM_IOCTL_START);
		}
	}
out:
	if (dump)
		fclose(dump);
	if (cap >= 0)
		close(cap);
	if (pb >= 0)
		close(pb);
	fprintf(stderr, "bt_bridge: sco: handle 0x%03x stopped: %lu periods, %lu invalid rx packets, %lu short tx, %lu tx bytes from host, %lu dropped\n",
		handle, periods, invalid, short_tx, txq_in, txq_drop);
	return NULL;
}

static void sco_stop(void)
{
	if (!running)
		return;
	stop_req = 1;
	pthread_join(thr, NULL);
	running = 0;
	stop_req = 0;
}

static void sco_start(int handle, int wb)
{
	sco_stop();
	pthread_mutex_lock(&lock);
	txq_len = 0;
	txq_drop = txq_in = 0;
	tx_primed = 0;
	pthread_mutex_unlock(&lock);
	wideband = wb;
	if (pthread_create(&thr, NULL, audio_thread, (void *)(intptr_t)handle) == 0)
		running = 1;
}

void sco_init(int vhci, pthread_mutex_t *vlock)
{
	vhci_fd = vhci;
	vhci_lock = vlock;
}

void sco_event(const uint8_t *f, size_t n)
{
	if (n < 3 || f[0] != 0x04)
		return;
	/* Synchronous Connection Complete */
	if (f[1] == 0x2c && n >= 20 && f[3] == 0) {
		int h = (f[4] | f[5] << 8) & 0x0fff;

		sco_handle = h;
		/* air mode 0x03 = transparent (mSBC), 0x02 = CVSD */
		sco_start(h, f[19] == 0x03);
	}
	/* Disconnection Complete */
	if (f[1] == 0x05 && n >= 7 && f[3] == 0 &&
	    ((f[4] | f[5] << 8) & 0x0fff) == sco_handle) {
		sco_stop();
		sco_handle = -1;
	}
}

/*
 * hci_vhci declares synchronous flow control, so the kernel enables it and
 * sends the next SCO packet only after Number of Completed Packets for the
 * last one; the controller never sends those (it gets no SCO over HCI).
 */
static void complete_host_packet(int handle)
{
	uint8_t e[] = { 0x04, 0x13, 5, 1, handle & 0xff, (handle >> 8) & 0x0f, 1, 0 };

	pthread_mutex_lock(vhci_lock);
	if (write(vhci_fd, e, sizeof(e)) < 0 && errno != ENXIO)
		fprintf(stderr, "bt_bridge: sco: vhci write: %s\n", strerror(errno));
	pthread_mutex_unlock(vhci_lock);
}

int sco_host_packet(const uint8_t *b, size_t n)
{
	size_t len, room;
	int handle;

	if (n < 4 || b[0] != 0x03)
		return 0;
	/* SCO data never goes to the controller: its audio path is BTCVSD */
	handle = (b[1] | b[2] << 8) & 0x0fff;
	complete_host_packet(handle);
	if (handle != sco_handle || !running)
		return 1;
	len = b[3] < n - 4 ? b[3] : n - 4;
	pthread_mutex_lock(&lock);
	/* about 4 interrupts of host data at most: keeps the latency low */
	room = (wideband ? 4 * TX_PERIOD : 8 * TX_PERIOD) - txq_len;
	if ((ssize_t)room < 0)
		room = 0;
	if (len > room) {	/* host ahead of the air clock: drop oldest */
		size_t d = len - room;

		memmove(txq, txq + d, txq_len - d);
		txq_len -= d;
		txq_drop += d;
	}
	txq_in += len;
	memcpy(txq + txq_len, b + 4, len);
	txq_len += len;
	pthread_mutex_unlock(&lock);
	return 1;
}
