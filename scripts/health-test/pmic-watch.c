// SPDX-License-Identifier: MIT
/*
 * Watch the ACT8846 power chip of the Radxa Rock: pmic-watch <seconds>. Run as root.
 * Reports input voltage below 4.0 V, chip above 120 C (flag, not a measurement), and main converters out of range.
 * Writes only the monitor registers 0x00 (threshold) and 0x01 (thermal flag on), never the voltage settings.
 */
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static int f;
static int rd(uint8_t reg)
{
	uint8_t v = 0;
	struct i2c_msg m[2] = { { 0x5a, 0, 1, &reg }, { 0x5a, I2C_M_RD, 1, &v } };
	struct i2c_rdwr_ioctl_data d = { m, 2 };
	return ioctl(f, I2C_RDWR, &d) < 0 ? -1 : v;
}
static int wr_monitor(uint8_t reg, uint8_t val)
{
	uint8_t b[2] = { reg, val };
	struct i2c_msg m = { 0x5a, 0, 2, b };
	struct i2c_rdwr_ioctl_data d = { &m, 1 };
	if (reg > 1) return -1;
	return ioctl(f, I2C_RDWR, &d) < 0 ? -1 : 0;
}
int main(int c, char **v)
{
	static const uint8_t ok[4] = { 0x12, 0x22, 0x32, 0x42 };
	static const char *name[4] = { "DDR", "LOG", "ARM", "IO" };
	long n = 0, low = 0, hot = 0, err = 0, bad[4] = { 0 };
	int s0, s1, i, r;
	time_t end;

	f = open("/dev/i2c-1", O_RDWR);
	if (f < 0) { perror("i2c-1"); return 1; }
	s0 = rd(0); s1 = rd(1);
	if (s0 < 0 || s1 < 0) { puts("power chip does not answer"); return 1; }
	printf("start: 00=%02x 01=%02x", s0, s1);
	for (i = 0; i < 4; i++) printf(" %s=%02x", name[i], rd(ok[i]));
	puts("");
	if (wr_monitor(0, (s0 & 0x90) | 0x0f) || wr_monitor(1, (s1 & 0x3f) | 0x80)) { puts("cannot set monitor"); return 1; }
	usleep(50000);
	printf("monitor on: 00=%02x 01=%02x\n", rd(0), rd(1));
	end = time(0) + (c > 1 ? atoi(v[1]) : 10);
	while (time(0) < end) {
		if ((r = rd(0)) < 0) err++; else if (r & 0x20) low++;
		if ((r = rd(1)) < 0) err++; else if (r & 0x40) hot++;
		for (i = 0; i < 4; i++) if ((r = rd(ok[i])) < 0) err++; else if (!(r & 1)) bad[i]++;
		n++; usleep(5000);
	}
	printf("checks %ld, input below 4.0 V %ld, above 120 C %ld, read errors %ld, out of range: DDR %ld LOG %ld ARM %ld IO %ld\n",
	       n, low, hot, err, bad[0], bad[1], bad[2], bad[3]);
	return 0;
}
