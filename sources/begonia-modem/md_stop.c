/* begonia: stop the modem through CCCI (CCCI_IOC_DO_STOP_MD, flight mode),
 * as the stock ccci_mdinit does on "enter deep flight". Test tool. */
#include <fcntl.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>
#define CCCI_IOC_MAGIC 'C'
#define CCCI_IOC_GET_MD_STATE	_IOR(CCCI_IOC_MAGIC, 1, unsigned int)
#define CCCI_IOC_DO_STOP_MD	_IO(CCCI_IOC_MAGIC, 12)
int main(void)
{
	unsigned int data = 1, st = 0;
	int fd = open("/dev/ccci_monitor", O_RDWR);

	if (fd < 0) { perror("open"); return 1; }
	ioctl(fd, CCCI_IOC_GET_MD_STATE, &st);
	printf("state before %u\n", st);
	if (ioctl(fd, CCCI_IOC_DO_STOP_MD, &data)) { printf("stop: %s\n", strerror(errno)); return 1; }
	printf("stop requested\n");
	return 0;
}
