// SPDX-License-Identifier: GPL-2.0
/*
 * Block device for Rockchip's NAND FTL (rk_ftl_arm_v7.S) on current kernels.
 * Small replacement for drivers/rk_nand/rk_nand_base.c and rk_nand_blk.c.
 *
 * The FTL starts when "ro" or "rw" is written to the device's "mode" file, or at
 * boot with rknand.start=ro or rknand.start=rw on the kernel command line.
 * ro: rknand_block_writes turns the FTL's program and erase commands into
 *     no-ops, and the flash stays write protected.
 * rw: the root partition accepts writes. The boot partition does too after
 *     echo 1 > /sys/module/rknand/parameters/boot_writable
 *     Never pass sectors below BOOT_START to FtlWrite: 64-2047 rewrite the
 *     boot loader.
 * The mode can't change later: after a start with blocked writes the FTL's
 * memory no longer matches the flash.
 */
#include <linux/blk-mq.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/kthread.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#define RKNAND_MAX_SECTORS 128
#define BOOT_START 0x2000
#define ROOT_START 0xa000

int rk_ftl_init(void);
int rk_ftl_get_capacity(void);
int FtlRead(u8 lun, u32 index, u32 sectors, u8 *buf);
int FtlWrite(u8 lun, u32 index, u32 sectors, u8 *buf);
int rk_ftl_garbage_collect(u32 mode, u32 pages);
void rk_ftl_cache_write_back(void);
void rk_ftl_de_init(void);

/* Tested by the gates that prepare-ftl.py adds to the FTL */
int rknand_block_writes = 1;

static enum { IDLE, READ_ONLY, READ_WRITE, FAILED, CLOSED } mode;
static const char * const mode_names[] = { "idle", "ro", "rw", "failed", "closed" };

static char *start = "";
module_param(start, charp, 0444);
MODULE_PARM_DESC(start, "ro or rw: start the FTL at boot");

static bool boot_writable;
static struct gendisk *boot_disk;

static int boot_writable_set(const char *val, const struct kernel_param *kp)
{
	int ret = param_set_bool(val, kp);

	if (!ret && boot_disk)
		set_disk_ro(boot_disk, !boot_writable);
	return ret;
}
static const struct kernel_param_ops boot_writable_ops = { .set = boot_writable_set, .get = param_get_bool };
module_param_cb(boot_writable, &boot_writable_ops, &boot_writable, 0644);
MODULE_PARM_DESC(boot_writable, "allow writing the kernel to the boot partition");

static struct device *nand_dev;
static void __iomem *nand_regs;
static unsigned long nand_rate;
static DEFINE_MUTEX(nand_lock);
static u8 *nand_buf;
static struct blk_mq_tag_set nand_tags;
static struct task_struct *gc_task;
static DECLARE_WAIT_QUEUE_HEAD(gc_wait);
static bool gc_kick;

/* Called by the FTL. The assembly needs real symbols, so no static inlines. */
void *ftl_malloc(int size);
void ftl_free(void *buf);
int rknand_get_clk_rate(int id);
unsigned long rknand_dma_map_single(unsigned long ptr, int size, int dir);
void rknand_dma_unmap_single(unsigned long ptr, int size, int dir);
int rknand_flash_cs_init(int id);
int rknand_get_reg_addr(unsigned long *nandc0, unsigned long *nandc1);
unsigned long rk_copy_from_user(void *to, const void __user *from, unsigned long n);
unsigned long rk_copy_to_user(void __user *to, const void *from, unsigned long n);
int rk_nandc_irq_init(void);
void rknand_dev_flush(void);
void rknand_device_lock(void);
void rknand_device_unlock(void);
int rknand_sys_storage_init(void);
void rknand_usleep_range(unsigned long min, unsigned long max);
unsigned int rknand_jiffies_to_msecs(unsigned long j);

void *ftl_malloc(int size) { return kmalloc(size, GFP_KERNEL); }
void ftl_free(void *buf) { kfree(buf); }
int rknand_get_clk_rate(int id) { return nand_rate; }
unsigned long rknand_dma_map_single(unsigned long ptr, int size, int dir)
{
	return dma_map_single(nand_dev, (void *)ptr, size, dir ? DMA_TO_DEVICE : DMA_FROM_DEVICE);
}
void rknand_dma_unmap_single(unsigned long ptr, int size, int dir)
{
	dma_unmap_single(nand_dev, (dma_addr_t)ptr, size, dir ? DMA_TO_DEVICE : DMA_FROM_DEVICE);
}
int rknand_flash_cs_init(int id) { return 0; }
int rknand_get_reg_addr(unsigned long *nandc0, unsigned long *nandc1)
{
	*nandc0 = (unsigned long)nand_regs;
	*nandc1 = 0;
	return 0;
}
unsigned long rk_copy_from_user(void *to, const void __user *from, unsigned long n) { return copy_from_user(to, from, n); }
unsigned long rk_copy_to_user(void __user *to, const void *from, unsigned long n) { return copy_to_user(to, from, n); }
int rk_nandc_irq_init(void) { return 0; }	/* the FTL polls */
void rknand_dev_flush(void) { }
void rknand_device_lock(void) { mutex_lock(&nand_lock); }
void rknand_device_unlock(void) { mutex_unlock(&nand_lock); }
int rknand_sys_storage_init(void) { return 0; }
void rknand_usleep_range(unsigned long min, unsigned long max) { usleep_range(min, max); }
unsigned int rknand_jiffies_to_msecs(unsigned long j) { return jiffies_to_msecs(j); }

static blk_status_t rknand_transfer(struct request *rq, u32 first)
{
	u32 start = blk_rq_pos(rq) + first, count = blk_rq_sectors(rq);
	struct req_iterator iter;
	struct bio_vec bv;
	u8 *p = nand_buf;

	if (mode != READ_ONLY && mode != READ_WRITE)
		return BLK_STS_IOERR;

	switch (req_op(rq)) {
	case REQ_OP_READ:
		if (count > RKNAND_MAX_SECTORS || FtlRead(0, start, count, nand_buf))
			return BLK_STS_IOERR;
		rq_for_each_segment(bv, rq, iter) {
			memcpy_to_bvec(&bv, p);
			p += bv.bv_len;
		}
		return BLK_STS_OK;
	case REQ_OP_WRITE:
		if (mode != READ_WRITE || count > RKNAND_MAX_SECTORS)
			return BLK_STS_IOERR;
		if (!(first == ROOT_START && start >= ROOT_START) &&
		    !(first == BOOT_START && start >= BOOT_START &&
		      start + count <= ROOT_START && READ_ONCE(boot_writable)))
			return BLK_STS_IOERR;
		rq_for_each_segment(bv, rq, iter) {
			memcpy_from_bvec(p, &bv);
			p += bv.bv_len;
		}
		return FtlWrite(0, start, count, nand_buf) ? BLK_STS_IOERR : BLK_STS_OK;
	case REQ_OP_FLUSH:
		if (mode == READ_WRITE)
			rk_ftl_cache_write_back();
		return BLK_STS_OK;
	default:
		return BLK_STS_NOTSUPP;
	}
}

static blk_status_t rknand_queue_rq(struct blk_mq_hw_ctx *hctx, const struct blk_mq_queue_data *bd)
{
	blk_status_t st;

	blk_mq_start_request(bd->rq);
	mutex_lock(&nand_lock);
	st = rknand_transfer(bd->rq, (unsigned long)hctx->queue->queuedata);
	gc_kick = true;
	mutex_unlock(&nand_lock);
	blk_mq_end_request(bd->rq, st);
	wake_up(&gc_wait);
	return BLK_STS_OK;
}

/* Garbage collection when idle, and write back 0.1 s after the last request */
static int rknand_gc(void *unused)
{
	unsigned int idle = 0, done = 0;
	long delay = HZ / 50;

	while (!kthread_should_stop()) {
		wait_event_interruptible_timeout(gc_wait, READ_ONCE(gc_kick) || kthread_should_stop(), delay);
		delay = HZ / 50;
		if (xchg(&gc_kick, false)) {
			idle = 0;
			done = 0;
			schedule_timeout_interruptible(delay);
			continue;
		}
		if (!mutex_trylock(&nand_lock))
			continue;
		if (rk_ftl_garbage_collect(1, 0))
			done = 0;
		else
			done++;
		if (++idle == 5)
			rk_ftl_cache_write_back();
		mutex_unlock(&nand_lock);
		if (idle >= 10 && done)
			delay = done > 10 ? 10 * HZ : HZ;
	}
	return 0;
}

static const struct blk_mq_ops rknand_mq_ops = { .queue_rq = rknand_queue_rq };
static const struct block_device_operations rknand_fops = { .owner = THIS_MODULE };

static int rknand_add(const char *name, u32 start, u32 sectors, bool cache, bool writable)
{
	struct queue_limits lim = {
		.logical_block_size = 512,
		.max_hw_sectors = RKNAND_MAX_SECTORS,
		.max_segments = RKNAND_MAX_SECTORS,
		.features = cache ? BLK_FEAT_WRITE_CACHE : 0,
	};
	struct gendisk *gd = blk_mq_alloc_disk(&nand_tags, &lim, (void *)(unsigned long)start);

	if (IS_ERR(gd))
		return PTR_ERR(gd);
	gd->fops = &rknand_fops;
	gd->flags |= GENHD_FL_NO_PART;
	strscpy(gd->disk_name, name, sizeof(gd->disk_name));
	set_capacity(gd, sectors);
	set_disk_ro(gd, !writable);
	if (start == BOOT_START)
		boot_disk = gd;
	return device_add_disk(nand_dev, gd, NULL);
}

static int rknand_start(bool writable)
{
	u32 cap;
	int ret;

	dev_info(nand_dev, "starting FTL, writes %s, clock %lu Hz\n",
		 writable ? "ALLOWED" : "blocked", nand_rate);
	mutex_lock(&nand_lock);
	rknand_block_writes = !writable;
	ret = rk_ftl_init();
	cap = rk_ftl_get_capacity();
	mutex_unlock(&nand_lock);
	if (ret || cap <= ROOT_START) {
		dev_err(nand_dev, "FTL did not start: %d, capacity %u\n", ret, cap);
		return -ENODEV;
	}
	dev_info(nand_dev, "capacity %u sectors, control register %#x\n", cap, readl(nand_regs));

	ret = blk_mq_alloc_sq_tag_set(&nand_tags, &rknand_mq_ops, 4, BLK_MQ_F_BLOCKING);
	if (ret)
		return ret;
	mode = writable ? READ_WRITE : READ_ONLY;
	if (writable) {
		gc_task = kthread_run(rknand_gc, NULL, "rknand_gc");
		if (IS_ERR(gc_task)) {
			ret = PTR_ERR(gc_task);
			gc_task = NULL;
			return ret;
		}
	}
	/* Same layout as the mtdparts= line of the 3.0 kernel */
	ret = rknand_add("rknand_boot", BOOT_START, ROOT_START - BOOT_START, writable, writable && boot_writable);
	if (!ret)
		ret = rknand_add("rknand_root", ROOT_START, cap - ROOT_START, writable, writable);
	if (!ret && !writable)
		ret = rknand_add("rknand_all", 0, cap, false, false);
	return ret;
}

static ssize_t mode_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%s\n", mode_names[mode]);
}

static ssize_t mode_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t n)
{
	static DEFINE_MUTEX(start_lock);
	bool rw = sysfs_streq(buf, "rw");
	int ret;

	if (!rw && !sysfs_streq(buf, "ro"))
		return -EINVAL;
	mutex_lock(&start_lock);
	ret = mode == IDLE ? rknand_start(rw) : -EBUSY;
	if (ret && ret != -EBUSY)
		mode = FAILED;
	mutex_unlock(&start_lock);
	return ret ?: n;
}
static DEVICE_ATTR_RW(mode);
static struct attribute *rknand_attrs[] = { &dev_attr_mode.attr, NULL };
ATTRIBUTE_GROUPS(rknand);

static int rknand_probe(struct platform_device *pdev)
{
	struct clk *clk = devm_clk_get_enabled(&pdev->dev, "ahb");
	int ret;

	if (IS_ERR(clk))
		return PTR_ERR(clk);
	nand_regs = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(nand_regs))
		return PTR_ERR(nand_regs);
	nand_dev = &pdev->dev;
	nand_rate = clk_get_rate(clk);
	ret = dma_set_mask_and_coherent(nand_dev, DMA_BIT_MASK(32));
	if (ret)
		return ret;
	nand_buf = kmalloc(RKNAND_MAX_SECTORS * 512, GFP_KERNEL);
	if (!nand_buf)
		return -ENOMEM;
	if (!strcmp(start, "ro") || !strcmp(start, "rw")) {
		ret = rknand_start(!strcmp(start, "rw"));
		if (ret)
			mode = FAILED;	/* keep the device, so the state can be read */
	}
	return 0;
}

/* Restart or power off: save the FTL's tables, after that nothing may touch the flash */
static void rknand_shutdown(struct platform_device *pdev)
{
	if (gc_task)
		kthread_stop(gc_task);
	gc_task = NULL;
	mutex_lock(&nand_lock);
	if (mode == READ_WRITE) {
		rk_ftl_de_init();
		dev_info(nand_dev, "FTL closed\n");
	}
	mode = CLOSED;
	mutex_unlock(&nand_lock);
}

static const struct of_device_id rknand_match[] = { { .compatible = "rockchip,rk-nandc" }, { } };
static struct platform_driver rknand_driver = {
	.probe = rknand_probe,
	.shutdown = rknand_shutdown,
	.driver = { .name = "rknand", .of_match_table = rknand_match, .suppress_bind_attrs = true,
		    .dev_groups = rknand_groups },
};
builtin_platform_driver(rknand_driver);
