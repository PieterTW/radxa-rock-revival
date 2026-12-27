# Is there an open NAND driver? (checked 2026-12-27, Linux master)
- **Controller: yes.** `drivers/mtd/nand/raw/rockchip-nand-controller.c` (Rockchip, 2020, GPL/MIT). Its Kconfig names RK3188, and `rk3xxx.dtsi` has the
  node (disabled). The Radxa Rock device tree does not switch it on.
- **Storage layer (FTL): not in mainline.** NAND contents written by the closed module can't be read by the open driver alone.
  Rockchip's 4.4 vendor kernel is reported to ship its FTL as assembly (`rk_ftl_arm_v7.S`). Not checked: licence, RK3188 support, compatible format.
- **Our flash is MLC** (ID `2c 64 44 4b a9`: bits 2-3 of the third byte = 2 bits per cell). UBI refuses MLC, because it would lose data,
  unless the partition runs in SLC mode. That halves the capacity (about 4 GB) and needs a page pairing scheme, which `nand_micron.c` lacks.
- Starting from NAND would also need another bootloader setup, as the current loader expects Rockchip's format.
- HDMI: `rk3188-radxarock.dts` has no HDMI output, and no RK616 mention.
