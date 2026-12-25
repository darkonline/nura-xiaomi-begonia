/* fp_capture — experimental image capture from the FPC1022 fingerprint
 * sensor of begonia (SPI0, reset GPIO3, interrupt GPIO4) from user space.
 *
 * Register map and commands of the FPC102x family as in the GPL fpc1020
 * driver by Fingerprint Cards AB (Android msm kernel,
 * drivers/input/fingerprint/fpc1020_*). FPC1022 (HWID 0x1023) is not in
 * that driver's table, so geometry and setup values are probed here.
 *
 *   fp_capture [-d /dev/spidev0.0] dump
 *       hardware reset, HWID, status and the setup registers (read only
 *       after the reset)
 *   fp_capture [-d DEV] capture OUT.pgm [ROWS COLS]
 *       reset, optional crop, CAPTURE_IMAGE, wait for the interrupt,
 *       READ_IMAGE, save 8-bit PGM. Without ROWS COLS the capture size
 *       register as left by the reset is used.
 *
 * Writes go to the sensor's own registers only.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/gpio.h>
#include <linux/spi/spidev.h>

#define GPIO_RST 3
#define GPIO_IRQ 4
#define SPI_HZ 4800000

#define REG_FPC_STATUS 0x14
#define REG_READ_IRQ 0x18
#define REG_READ_IRQ_CLEAR 0x1c
#define REG_READ_ERR_CLEAR 0x38
#define REG_FPC_CONFIG 0x44
#define REG_IMG_SMPL_SETUP 0x4c
#define REG_CLOCK_CONFIG 0x50
#define REG_IMG_CAPT_SIZE 0x54
#define REG_IMAGE_SETUP 0x5c
#define REG_SAMPLE_PX_DLY 0x68
#define REG_PXL_RST_DLY 0x6c
#define REG_FINGER_DRIVE_CONF 0x8c
#define REG_FINGER_DRIVE_DLY 0x90
#define REG_ADC_SETUP 0x9c
#define REG_ADC_SHIFT_GAIN 0xa0
#define REG_PXL_CTRL 0xa8
#define REG_FPC_DEBUG 0xd0
#define REG_FINGER_PRESENT 0xd4
#define REG_FNGR_DET_THRES 0xd8
#define REG_FNGR_DET_CNTR 0xdc
#define REG_HWID 0xfc

#define CMD_FINGER_PRESENT_QUERY 0x20
#define CMD_ACTIVATE_IDLE 0x34
#define CMD_CAPTURE_IMAGE 0xc0
#define CMD_READ_IMAGE 0xc4
#define CMD_SOFT_RESET 0xf8

#define IRQ_FIFO_NEW_DATA 0x20
#define IRQ_COMMAND_DONE 0x80

static int spi, lines;

static void usleep_ns(long us)
{
	struct timespec ts = { us / 1000000, (us % 1000000) * 1000 };
	nanosleep(&ts, NULL);
}

static int xfer(const uint8_t *tx, uint8_t *rx, unsigned n)
{
	struct spi_ioc_transfer t = { .tx_buf = (unsigned long)tx, .rx_buf = (unsigned long)rx,
				      .len = n, .speed_hz = SPI_HZ, .bits_per_word = 8 };
	if (ioctl(spi, SPI_IOC_MESSAGE(1), &t) < 0) {
		perror("spi");
		exit(1);
	}
	return 0;
}

/* status and debug registers have one dummy byte after the address */
static unsigned dummy(uint8_t reg)
{
	return reg == REG_FPC_STATUS || reg == REG_FPC_DEBUG;
}

static uint64_t reg_read(uint8_t reg, unsigned size)
{
	uint8_t tx[16] = { reg }, rx[16] = { 0 };
	unsigned d = dummy(reg);
	uint64_t v = 0;
	xfer(tx, rx, 1 + d + size);
	for (unsigned i = 0; i < size; i++)
		v = v << 8 | rx[1 + d + i];
	return v;
}

static void reg_write(uint8_t reg, unsigned size, uint64_t v)
{
	uint8_t tx[16] = { reg }, rx[16];
	for (unsigned i = 0; i < size; i++)
		tx[1 + i] = v >> (8 * (size - 1 - i));
	xfer(tx, rx, 1 + size);
}

static void cmd(uint8_t c)
{
	uint8_t tx[1] = { c }, rx[1];
	xfer(tx, rx, 1);
}

static void gpio_open(void)
{
	struct gpio_v2_line_request req = { 0 };
	int chip = open("/dev/gpiochip0", O_RDWR);
	if (chip < 0) {
		perror("gpiochip0");
		exit(1);
	}
	req.offsets[0] = GPIO_RST;
	req.offsets[1] = GPIO_IRQ;
	req.num_lines = 2;
	strcpy(req.consumer, "fp_capture");
	req.config.flags = GPIO_V2_LINE_FLAG_INPUT;
	req.config.num_attrs = 2;
	req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_FLAGS;
	req.config.attrs[0].attr.flags = GPIO_V2_LINE_FLAG_OUTPUT;
	req.config.attrs[0].mask = 1;
	req.config.attrs[1].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
	req.config.attrs[1].attr.values = 1; /* reset released */
	req.config.attrs[1].mask = 1;
	if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req) < 0) {
		perror("GPIO_V2_GET_LINE");
		exit(1);
	}
	lines = req.fd;
}

static void set_rst(int v)
{
	struct gpio_v2_line_values lv = { .bits = v ? 1 : 0, .mask = 1 };
	if (ioctl(lines, GPIO_V2_LINE_SET_VALUES_IOCTL, &lv) < 0)
		perror("set reset");
}

static int get_irq(void)
{
	struct gpio_v2_line_values lv = { .mask = 2 };
	if (ioctl(lines, GPIO_V2_LINE_GET_VALUES_IOCTL, &lv) < 0)
		perror("get irq");
	return !!(lv.bits & 2);
}

/* wait until the interrupt line is high; returns ms waited or -1 */
static int wait_irq(int timeout_ms)
{
	for (int t = 0; t <= timeout_ms * 10; t++) {
		if (get_irq())
			return t / 10;
		usleep_ns(100);
	}
	return -1;
}

static void hw_reset(void)
{
	/* fpc1020: high 100 us, low 1500 us, high 1250 us */
	set_rst(1);
	usleep_ns(100);
	set_rst(0);
	usleep_ns(1500);
	set_rst(1);
	usleep_ns(1250);
	int w = wait_irq(100);
	printf("reset: irq %s (%d ms)\n", w < 0 ? "did not rise" : "high", w);
	printf("irq-with-clear after reset: 0x%02llx\n", (unsigned long long)reg_read(REG_READ_IRQ_CLEAR, 1));
	printf("irq line now: %d\n", get_irq());
}

static void dump(void)
{
	static const struct { uint8_t r; unsigned n; const char *name; } regs[] = {
		{ REG_HWID, 2, "HWID" },
		{ REG_FPC_STATUS, 1, "FPC_STATUS" },
		{ REG_READ_IRQ, 1, "READ_IRQ" },
		{ REG_FPC_CONFIG, 1, "FPC_CONFIG" },
		{ REG_IMG_SMPL_SETUP, 3, "IMG_SMPL_SETUP" },
		{ REG_CLOCK_CONFIG, 1, "CLOCK_CONFIG" },
		{ REG_IMG_CAPT_SIZE, 4, "IMG_CAPT_SIZE" },
		{ REG_IMAGE_SETUP, 1, "IMAGE_SETUP" },
		{ REG_SAMPLE_PX_DLY, 8, "SAMPLE_PX_DLY" },
		{ REG_PXL_RST_DLY, 1, "PXL_RST_DLY" },
		{ REG_FINGER_DRIVE_CONF, 1, "FINGER_DRIVE_CONF" },
		{ REG_FINGER_DRIVE_DLY, 1, "FINGER_DRIVE_DLY" },
		{ REG_ADC_SETUP, 5, "ADC_SETUP" },
		{ REG_ADC_SHIFT_GAIN, 2, "ADC_SHIFT_GAIN" },
		{ REG_PXL_CTRL, 2, "PXL_CTRL" },
		{ REG_FPC_DEBUG, 1, "FPC_DEBUG" },
		{ REG_FINGER_PRESENT, 2, "FINGER_PRESENT" },
		{ REG_FNGR_DET_THRES, 1, "FNGR_DET_THRES" },
		{ REG_FNGR_DET_CNTR, 2, "FNGR_DET_CNTR" },
	};
	for (unsigned i = 0; i < sizeof(regs) / sizeof(regs[0]); i++)
		printf("%-18s 0x%02x = 0x%0*llx\n", regs[i].name, regs[i].r, regs[i].n * 2,
		       (unsigned long long)reg_read(regs[i].r, regs[i].n));
}

static int capture(const char *out, int rows, int cols)
{
	uint64_t size;
	if (rows > 0 && cols > 0) {
		/* [first_row][num_rows][first_col][num_cols], columns in ADC groups of 8 */
		reg_write(REG_IMG_CAPT_SIZE, 4, (uint64_t)rows << 16 | (cols / 8));
	}
	size = reg_read(REG_IMG_CAPT_SIZE, 4);
	printf("IMG_CAPT_SIZE = 0x%08llx\n", (unsigned long long)size);
	if (rows <= 0 || cols <= 0) {
		rows = (size >> 16) & 0xff;
		cols = (size & 0xff) * 8;
	}
	if (rows <= 0 || cols <= 0 || rows * cols > 256 * 256) {
		fprintf(stderr, "implausible size %dx%d\n", rows, cols);
		return 1;
	}
	cmd(CMD_CAPTURE_IMAGE);
	int w = wait_irq(500);
	uint8_t irq = reg_read(REG_READ_IRQ_CLEAR, 1);
	printf("capture: irq line %s after %d ms, irq status 0x%02x\n", w < 0 ? "timeout" : "high", w, irq);

	unsigned n = rows * cols;
	uint8_t *tx = calloc(1, n + 2), *rx = calloc(1, n + 2);
	tx[0] = CMD_READ_IMAGE;
	xfer(tx, rx, n + 2); /* command, one dummy byte, then pixels */
	FILE *f = fopen(out, "wb");
	if (!f) {
		perror(out);
		return 1;
	}
	fprintf(f, "P5\n%d %d\n255\n", cols, rows);
	fwrite(rx + 2, 1, n, f);
	fclose(f);
	unsigned mn = 255, mx = 0, sum = 0;
	for (unsigned i = 0; i < n; i++) {
		uint8_t p = rx[2 + i];
		mn = p < mn ? p : mn;
		mx = p > mx ? p : mx;
		sum += p;
	}
	printf("image %dx%d -> %s: min %u max %u mean %.1f\n", cols, rows, out, mn, mx, (double)sum / n);
	printf("error-with-clear: 0x%02llx\n", (unsigned long long)reg_read(REG_READ_ERR_CLEAR, 1));
	return 0;
}

int main(int argc, char **argv)
{
	const char *dev = "/dev/spidev0.0";
	uint8_t mode = SPI_MODE_0;
	int a = 1;
	if (argc > 2 && !strcmp(argv[1], "-d")) {
		dev = argv[2];
		a = 3;
	}
	if (a >= argc) {
		fprintf(stderr, "usage: %s [-d DEV] dump | capture OUT.pgm [ROWS COLS]\n", argv[0]);
		return 2;
	}
	spi = open(dev, O_RDWR);
	if (spi < 0) {
		perror(dev);
		return 1;
	}
	ioctl(spi, SPI_IOC_WR_MODE, &mode);
	gpio_open();
	hw_reset();
	if (!strcmp(argv[a], "dump")) {
		dump();
		return 0;
	}
	if (!strcmp(argv[a], "capture") && a + 1 < argc)
		return capture(argv[a + 1], a + 3 < argc ? atoi(argv[a + 2]) : 0,
			       a + 3 < argc ? atoi(argv[a + 3]) : 0);
	fprintf(stderr, "unknown command\n");
	return 2;
}
