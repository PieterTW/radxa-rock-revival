# Status (2026-12-27)

**Nothing has been flashed yet.** The board works. Next: flash Radxa's Rabian image to NAND.

## Hardware
- RK3188 quad-core, 2 GB RAM, 8 GB NAND, Ethernet and HDMI working. No model name on the PCB.
- Almost certainly a **Rock Pro**: the boot log shows an RK616 HDMI chip, which Radxa's kernel enables for the Pro; the standard Rock config uses a CAT66121.

## What works
- Boots its old NAND system (kernel 3.0.36, August 2014) without an SD card.
- Boots Radxa's Ubuntu 14.04 SD image with the card inserted. The card wins over NAND, so it doubles as a rescue system.
- Loader mode over USB: detected as `2207:310B`.
- An x64 Windows laptop is prepared with the `rockusb` driver and RKBatchTool 1.7. The board has not been connected to it yet.

## Constraints
- Rockchip's `rockusb` driver has no ARM64 version, so a Snapdragon Windows laptop can't use the normal flashing tools.
- NAND did not show up in the system booted from SD, so flashing NAND from there looks unlikely.
- Mainline Linux has a driver for this NAND controller family, but the Radxa Rock device tree doesn't enable it. The NAND is probably MLC (not verified), which UBI refuses.
- So an all-NAND system means Radxa's 3.0.36 kernel, and roughly Debian 8 (what Radxa's 2018 Rabian image contains).

## Plan
1. ~~Inspect the Rabian 2018-11-02 image~~ Done: made for `radxa_rock_pro`, Debian 8 (jessie), internal checksum OK.
2. Flash it unmodified from the x64 laptop. No backup needed (owner's decision).
3. Build our own 3.0.36 kernel and replace only the boot partition.

## Sources
Kernel `radxa/linux-rockchip` (`radxa-stable-3.0`, `radxa_rock_pro_linux_hdmi_defconfig`), `radxa/u-boot-rockchip`, `radxa/rockchip-pack-tools`, `radxa/rabian-build`.
