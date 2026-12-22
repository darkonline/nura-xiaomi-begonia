/* trigger a CONNSYS (STP) assert through /dev/stpwmt, for recovery tests */
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#define WMT_IOCTL_WMT_STP_ASSERT_CTRL _IOW(0xa0, 27, int)
int main(void)
{
	int fd = open("/dev/stpwmt", O_RDWR | O_NOCTTY), r;
	if (fd < 0) { perror("open"); return 1; }
	r = ioctl(fd, WMT_IOCTL_WMT_STP_ASSERT_CTRL, 0);
	printf("assert ioctl: %d\n", r);
	close(fd);
	return r != 0;
}
