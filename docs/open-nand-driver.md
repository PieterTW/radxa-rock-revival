# Is there an open NAND driver? (checked 2026-12-27, Linux master)
- **Controller: yes.** `drivers/mtd/nand/raw/rockchip-nand-controller.c` (Rockchip, 2020, GPL/MIT). Its Kconfig names RK3188, and `rk3xxx.dtsi` has the
  node (disabled). The Radxa Rock device tree does not switch it on.
- **Storage layer (FTL): not in mainline.** NAND contents written by the closed module can't be read by the open driver alone.
  Rockchip's 4.4 vendor kernel is reported to ship its FTL as assembly (`rk_ftl_arm_v7.S`). Not checked: licence, RK3188 support, compatible format.
- **Our flash is MLC** (ID `2c 64 44 4b a9`: bits 2-3 of the third byte = 2 bits per cell). UBI refuses MLC, because it would lose data,
  unless the partition runs in SLC mode. That halves the capacity (about 4 GB) and needs a page pairing scheme, which `nand_micron.c` lacks.
- Starting from NAND would also need another bootloader setup, as the current loader expects Rockchip's format.
- HDMI: `rk3188-radxarock.dts` has no HDMI output, and no RK616 mention.

## Tested on the board: the open driver can read this NAND (2026-12-27)
Linux 6.18.71 from SD, with writes blocked (`kernel/mainline/nand-read-only-experiment.patch`).
- Detected as Micron MT29F64G08CBABAWP: 8 GiB, MLC, 2 MiB blocks, 8 KiB pages, 744 bytes spare, 40-bit ECC per 1 KiB.
- **What was missing: the scrambler.** Rockchip's FTL scrambles each page. Before a transfer, write `0xc0000000 | seed[page & 127]` to register 0x150
  (128 seeds, taken from the closed module's `random_seed`). The controller then descrambles by itself.
- Result: 310 of 316 sampled blocks read without errors (page 4 and 5 of every 13th block). 1961 pieces of 1 KiB match our kernel or
  Radxa's system image exactly. Not readable: blocks 0, 13, 91, 4043, 4069, 4095. Cause not checked; some may be loader blocks with another format, or bad blocks.
- **Danger:** unpatched, this driver scans for bad blocks and writes its own table to the flash on first start. Never enable it on a NAND with data you need.
- The pages are in the FTL's own order. Reading files needs its mapping, or a new layout that replaces it.

## What a current system on NAND still needs
1. Scrambling for writes as well.
2. A safe way to use MLC: SLC mode (about 4 GB) with the right page pairing for this chip, then UBI.
3. A list of the real bad blocks before erasing: the factory marks may have been overwritten by the vendor FTL.
4. A way to start from it: the old loader only reads Rockchip's own format.
