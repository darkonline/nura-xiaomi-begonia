/* fp_probe /dev/spidevX.Y — read chip IDs of a Goodix or FPC fingerprint
 * sensor on SPI (read-only commands). */
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

static int fd;

static void xfer(const uint8_t *tx, uint8_t *rx, int n, const char *what)
{
	struct spi_ioc_transfer t = { .tx_buf = (unsigned long)tx, .rx_buf = (unsigned long)rx,
				      .len = n, .speed_hz = 1000000, .bits_per_word = 8 };
	int r = ioctl(fd, SPI_IOC_MESSAGE(1), &t);
	printf("%-22s r=%d rx:", what, r);
	for (int i = 0; i < n; i++) printf(" %02x", rx[i]);
	printf("\n");
}

/* Goodix: F0 addr16 (write address), then F1 + read */
static void gf_read(uint16_t addr, int len)
{
	uint8_t tx[64] = { 0xf0, addr >> 8, addr & 0xff }, rx[64];
	char w[32];
	xfer(tx, rx, 3, "gf addr");
	memset(tx, 0, sizeof(tx)); tx[0] = 0xf1;
	snprintf(w, sizeof(w), "gf read 0x%04x", addr);
	xfer(tx, rx, 1 + len, w);
}

int main(int argc, char **argv)
{
	uint8_t mode = SPI_MODE_0, tx[16] = { 0 }, rx[16];
	fd = open(argc > 1 ? argv[1] : "/dev/spidev0.0", O_RDWR);
	if (fd < 0) { perror("open"); return 1; }
	ioctl(fd, SPI_IOC_WR_MODE, &mode);
	xfer(tx, rx, 8, "idle (zeros)");
	tx[0] = 0xfc; xfer(tx, rx, 3, "fpc hwid FC");
	gf_read(0x0000, 8);
	gf_read(0x0004, 4);
	gf_read(0x0140, 4);
	gf_read(0x0142, 4);
	return 0;
}
