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

## Better route: Rockchip's own FTL, published under the GPL (found 2026-12-27)
[`drivers/rk_nand`](https://github.com/rockchip-linux/kernel/tree/develop-6.6/drivers/rk_nand) in Rockchip's kernels 4.4 to 6.6. The FTL is assembly (GPL v2 or later), the glue is C.
- FTL 5.0.63 (2021). Our closed module is 5.0.18 (2014).
- Contains the same table entry for our flash (`2c 64 44 4b a9`) and the same 128 scrambler seeds.
- Needs about 25 functions from the kernel and the glue. The block device part must be ported from 6.6 to 6.18.
- If it accepts the existing format, NAND keeps its layout, all 8 GB and the current loader. That would also solve starting from NAND.
- **Unknown:** whether it accepts data written by 5.0.18, and whether it works with the RK3188's older controller. It writes housekeeping data
  when it starts, so it can't be tested fully read only.

### Port to 6.18, read only: works (2026-12-27)
`kernel/mainline/rknand/`: a small block driver plus `prepare-ftl.py`, which edits Rockchip's `rk_ftl_arm_v7.S` (develop-6.1).
- The earlier note that it can't be tested read only was wrong: all program and erase commands go through six small functions. The script makes them
  return at once, and the flash's write protect stays on. No request to write is accepted by the block device either.
- The FTL polls the hardware, so no interrupt code is needed. Device tree: `&nfc` with `compatible = "rockchip,rk-nandc"`.
- **Result:** FTL 5.0.63 accepts the data written by 5.0.18. Same capacity and partitions as under 3.0.36.
- Boot image SHA-256 matches, ext4 is clean, 439 of 440 program files equal the SD card's copy (the other is the package list, changed on the card). 16.5 MB/s.
- `FtlMapWritePage error` appears four times at start: its housekeeping writes being blocked. The control register reads 0x200, so write protect (bit 8) is on.
- Next step, writing: see below.

### Writing: works (2026-12-27, 6.18.71-revival-nand2)
- The driver does nothing until `ro` or `rw` is written to `/sys/bus/platform/drivers/rknand/10500000.nand-controller/mode`. The choice is final until a restart.
- Only the root partition accepts writes. **Sectors 64-2047 of the FTL rewrite the boot loader**, so the driver refuses everything else.
- Write cache with flush, garbage collection when idle, and the FTL is closed at shutdown, like in Rockchip's own driver. No discard (TRIM).
- Backup first: whole NAND image on the SD card (`/root/nandbackup`, SHA-256 checked after unpacking).
- `scripts/nand-write-test/test.sh`: 256 MB file, 2000 small files, overwriting and deleting. All 1335 remaining files correct from flash and after a restart,
  the 653 existing files unchanged, ext4 clean, boot image unchanged, no kernel errors. 256 MB took 43 s (about 6 MB/s, including making the data).
- **3.0.36 with the closed module (FTL 5.0.18) starts from this NAND afterwards** (2026-12-28): all 1335 test files correct, 649 of 653 old files the same;
  the other four are logs, the random seed counter and a temporary script, all changed by the start itself. So both kernels can share the NAND.
- **Power cuts while writing: passed 3 of 3** (`power-cut.sh`: files are written one by one, and the last one confirmed is noted on another computer).
  After pulling the plug at file 473, 989 and 6498 every finished file was right, the 1991 older files unchanged, and ext4 clean after its normal recovery.
- **6.18 starts from the NAND, without SD card (2026-12-28).** Kernel command line: `root=/dev/rknand_root rknand.start=rw`. Rockchip's old loader reads the
  boot partition that 6.18 wrote. That partition is locked, except after `echo 1 > /sys/module/rknand/parameters/boot_writable`.
- Not tested yet: a nearly full disk, long-term use.
