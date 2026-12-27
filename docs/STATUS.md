# Status (2026-12-27)

## Current state (2026-12-27, evening)
- The board runs Alpine 3.25.1 from its own NAND on our patched 3.0.36 kernel, no SD card needed. See [alpine.md](alpine.md) and [kernel.md](kernel.md).
- Rescue: the SD card starts its own Alpine, and can read and write NAND after loading the patched module by hand. Restoring a kernel that way is not tested.
- Both kernels are in `/root/kernels` on the board.
- Experiment: the SD card now starts Linux 6.18.71, see [mainline.md](mainline.md). Until our 3.0.36 kernel is written back, it is **not** a rescue card.
- On 6.18 (SD card): HDMI works ([hdmi.md](hdmi.md)); NAND can be read and written with Rockchip's open storage layer ([open-nand-driver.md](open-nand-driver.md)).
- Starting from NAND after a full power cut works.
- Open: does 3.0.36 still start from NAND after 6.18 wrote to it, power loss while writing, starting 6.18 from NAND, one unexplained freeze on 6.18, Wi-Fi, sound, sometimes slow HTTPS (one timeout, one 5 s request), default password.

The sections below describe earlier stages.

**Revived.** The Rock Pro runs Debian 8.11 (Radxa's Rabian 2018-11-02 image) from its internal NAND.

## Current system
- Kernel 3.0.36+, built 2018-10-31. Root filesystem 7.3 GB, 1.5 GB used. Ethernet and SSH work.
- SSH host keys replaced: the image ships with keys shared by every Rabian install.
- `rtkit-daemon` (audio scheduling) fails to start. Harmless for normal use.
- HDMI works at 1080p, and came up by itself after a restart. The very first time, the cable had to be replugged.
- Not tested: sound, Wi-Fi, Bluetooth.
- Debian 8 gets no regular security updates. Don't expose the board to the internet.

## Hardware
- RK3188 quad-core, 2 GB RAM, 8 GB NAND. No model name on the PCB; an RK616 HDMI chip in the boot log points to a Rock Pro.
- With an SD card inserted, the board boots from the card: Radxa's Ubuntu 14.04 SD image works as a rescue system, but NAND was not visible from it (see [kernel.md](kernel.md)).

## How it was installed
Over the network, see [scripts/nand-over-ssh](../scripts/nand-over-ssh). USB flashing failed:
- Rockchip's USB driver has no ARM64 version, so a Snapdragon Windows laptop is out.
- On an x64 Windows laptop, AndroidTool 2.3 found the board in loader mode, but every command failed ("Test Device Fail",
  Windows error 6), with driver 5.12 and 4.8. Cause unknown.

## Limits
- Mainline Linux has a driver for this NAND controller family, but the Radxa Rock device tree doesn't enable it. The NAND is probably MLC
  (not verified), which UBI refuses. So an all-NAND system means Radxa's 3.0.36 kernel.
- The OS can be much newer than the kernel: programs from Alpine 3.25 and Debian 13 run on it, see [newer-systems.md](newer-systems.md).

## Next
1. Change the default password; test HDMI, sound and Wi-Fi.
2. Point apt at Debian's archive.
3. Choose a newer system (Alpine or Debian 13 without systemd) and test booting it.
4. Build our own 3.0.36 kernel and replace only the boot partition.

## Sources
Kernel `radxa/linux-rockchip` (`radxa-stable-3.0`, `radxa_rock_pro_linux_hdmi_defconfig`), `radxa/u-boot-rockchip`, `radxa/rockchip-pack-tools`, `radxa/rabian-build`.
