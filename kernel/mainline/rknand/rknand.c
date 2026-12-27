// SPDX-License-Identifier: GPL-2.0
/*
 * Block device for Rockchip's NAND FTL (rk_ftl_arm_v7.S) on current kernels.
 * Small replacement for drivers/rk_nand/rk_nand_base.c and rk_nand_blk.c.
 *
 * This version is READ ONLY: rknand_block_writes turns the FTL's program
 * and erase commands into no-ops, and the flash stays write protected.
 */
#include <linux/blk-mq.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#define RKNAND_MAX_SECTORS 128

int rk_ftl_init(void);
int rk_ftl_get_capacity(void);
int FtlRead(u8 lun, u32 index, u32 sectors, u8 *buf);

/* Tested by the gates that prepare-ftl.py adds to the FTL */
int rknand_block_writes = 1;

static struct device *nand_dev;
static void __iomem *nand_regs;
static unsigned long nand_rate;
static DEFINE_MUTEX(nand_lock);
static u8 *nand_buf;
static struct blk_mq_tag_set nand_tags;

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

static blk_status_t rknand_queue_rq(struct blk_mq_hw_ctx *hctx, const struct blk_mq_queue_data *bd)
{
	struct request *rq = bd->rq;
	u32 start = blk_rq_pos(rq) + (unsigned long)hctx->queue->queuedata;
	u32 count = blk_rq_sectors(rq);
	blk_status_t st = BLK_STS_OK;
	struct req_iterator iter;
	struct bio_vec bv;
	u8 *p = nand_buf;

	blk_mq_start_request(rq);
	if (req_op(rq) != REQ_OP_READ || count > RKNAND_MAX_SECTORS) {
		blk_mq_end_request(rq, BLK_STS_IOERR);
		return BLK_STS_OK;
	}

	mutex_lock(&nand_lock);
	if (FtlRead(0, start, count, nand_buf)) {
		st = BLK_STS_IOERR;
	} else {
		rq_for_each_segment(bv, rq, iter) {
			memcpy_to_bvec(&bv, p);
			p += bv.bv_len;
		}
	}
	mutex_unlock(&nand_lock);
	blk_mq_end_request(rq, st);
	return BLK_STS_OK;
}

static const struct blk_mq_ops rknand_mq_ops = { .queue_rq = rknand_queue_rq };
static const struct block_device_operations rknand_fops = { .owner = THIS_MODULE };

static int rknand_add(const char *name, u32 start, u32 sectors)
{
	struct queue_limits lim = {
		.logical_block_size = 512,
		.max_hw_sectors = RKNAND_MAX_SECTORS,
		.max_segments = RKNAND_MAX_SECTORS,
	};
	struct gendisk *gd = blk_mq_alloc_disk(&nand_tags, &lim, (void *)(unsigned long)start);

	if (IS_ERR(gd))
		return PTR_ERR(gd);
	gd->fops = &rknand_fops;
	gd->flags |= GENHD_FL_NO_PART;
	strscpy(gd->disk_name, name, sizeof(gd->disk_name));
	set_capacity(gd, sectors);
	set_disk_ro(gd, true);
	return device_add_disk(nand_dev, gd, NULL);
}

static int rknand_probe(struct platform_device *pdev)
{
	struct clk *clk = devm_clk_get_enabled(&pdev->dev, "ahb");
	u32 cap;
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

	dev_info(nand_dev, "starting FTL, writes blocked, clock %lu Hz\n", nand_rate);
	mutex_lock(&nand_lock);
	ret = rk_ftl_init();
	cap = rk_ftl_get_capacity();
	mutex_unlock(&nand_lock);
	if (ret) {
		dev_err(nand_dev, "FTL did not start: %d\n", ret);
		return -ENODEV;
	}
	dev_info(nand_dev, "capacity %u sectors, control register %#x\n", cap, readl(nand_regs));

	ret = blk_mq_alloc_sq_tag_set(&nand_tags, &rknand_mq_ops, 4, BLK_MQ_F_BLOCKING);
	if (ret)
		return ret;
	/* Same layout as the mtdparts= line of the 3.0 kernel */
	if (cap <= 0xa000)
		return -EINVAL;
	ret = rknand_add("rknand_boot", 0x2000, 0x8000);
	return ret ?: rknand_add("rknand_root", 0xa000, cap - 0xa000);
}

static const struct of_device_id rknand_match[] = { { .compatible = "rockchip,rk-nandc" }, { } };
static struct platform_driver rknand_driver = {
	.probe = rknand_probe,
	.driver = { .name = "rknand", .of_match_table = rknand_match, .suppress_bind_attrs = true },
};
builtin_platform_driver(rknand_driver);
