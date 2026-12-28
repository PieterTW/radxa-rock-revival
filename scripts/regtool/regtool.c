// SPDX-License-Identifier: MIT
/* Read and write registers on the running board, for debugging HDMI.
 * regtool m ADDR [VAL]   32-bit memory mapped register
 * regtool r REG [VAL]    RK616 register (I2C bus 2, address 0x50)
 * regtool d FIRST LAST   dump RK616 registers;  regtool D FIRST LAST  dump memory registers */
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <unistd.h>
static int ifd = -1;
/* Rockchip's 3.0 kernel has a longer struct i2c_msg */
struct old_msg { uint16_t addr, flags, len; uint8_t *buf; uint32_t scl_rate; int udelay; uint16_t read_type; };
static int rk(uint16_t reg, uint32_t *v, int wr)
{
	uint8_t b[6] = { reg, reg >> 8, *v, *v >> 8, *v >> 16, *v >> 24 }, r[4];
	struct i2c_msg m[2] = { { 0x50, 0, wr ? 6 : 2, b }, { 0x50, I2C_M_RD, 4, r } };
	struct i2c_rdwr_ioctl_data d = { m, wr ? 1 : 2 };
	if (ifd < 0 && (ifd = open("/dev/i2c-2", O_RDWR)) < 0) return perror("i2c"), -1;
	struct old_msg o[2] = { { 0x50, 0, wr ? 6 : 2, b, 100000 }, { 0x50, I2C_M_RD, 4, r, 100000 } };
	struct utsname u;
	uname(&u);
	if (u.release[0] == '3') d.msgs = (void *)o;
	if (ioctl(ifd, I2C_RDWR, &d) < 0) return perror("rk616"), -1;
	if (!wr) *v = r[0] | r[1] << 8 | r[2] << 16 | (uint32_t)r[3] << 24;
	return 0;
}
static volatile uint32_t *mem(uint32_t a)
{
	static int fd = -1;
	void *p;
	if (fd < 0) fd = open("/dev/mem", O_RDWR | O_SYNC);
	p = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, a & ~4095u);
	if (p == MAP_FAILED) { perror("mem"); exit(1); }
	return (volatile uint32_t *)((char *)p + (a & 4095));
}
int main(int c, char **v)
{
	uint32_t a, x = 0, i, e;
	if (c < 3) return 1;
	a = strtoul(v[2], 0, 16);
	if (c > 3) x = strtoul(v[3], 0, 16);
	switch (v[1][0]) {
	case 'm': if (c > 3) *mem(a) = x; printf("%08x=%08x\n", a, *mem(a)); break;
	case 'r': if (c > 3 && rk(a, &x, 1)) return 1; if (rk(a, &x, 0)) return 1; printf("%03x=%08x\n", a, x); break;
	case 'd': for (e = x, i = a; i <= e; i += 4) { if (rk(i, &x, 0)) return 1; printf("%03x=%x%s", i, x, (i - a) / 4 % 8 == 7 ? "\n" : " "); } puts(""); break;
	case 'D': for (e = x, i = a; i <= e; i += 4) printf("%03x=%08x%s", i & 4095, *mem(i), (i - a) / 4 % 8 == 7 ? "\n" : " "); puts(""); break;
	}
	return 0;
}
