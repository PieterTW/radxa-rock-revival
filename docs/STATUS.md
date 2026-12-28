# Status (2026-12-28)

## Current state
**The board runs Linux 7.4.0 and Alpine 3.25.1 from its own NAND, no SD card needed.**
- 7.4 is a short-lived stable series: move to 7.5 a few weeks after it appears, or go back to 6.18 (longterm). 6.18.71 is still in `/root/kernels`.
- Works: Ethernet, SSH, HDMI (1080p text console), NAND reading and writing, clean restarts, start after a power cut, hardware watchdog (started; a freeze was not simulated).
- About 50 MB of memory in use. 6.9 GB free.
- How: [mainline.md](mainline.md), [hdmi.md](hdmi.md), [open-nand-driver.md](open-nand-driver.md). Build: `kernel/mainline/build.sh`.
- Kernels are in `/root/kernels` on the board. Install one with `write-nand-kernel.sh <new> <sha256> <current> <sha256>`: it verifies, and puts the current one back if that fails.
- Rescue: the SD card has its own Alpine and a 7.4 kernel that leaves the NAND alone until told otherwise. Start the NAND with `echo rw > .../mode`
  ([open-nand-driver.md](open-nand-driver.md)), then put back a kernel with `write-nand-kernel.sh`; its `/root/kernels` has all kernels.
  The card also holds a verified image of the whole NAND from before the first write (`/root/nandbackup`). Restoring that is not tested.
- SSH on the NAND system: keys only (`DROPBEAR_OPTS="-w -s"`), no root login. The SD card's own system still allows password login.
- Wi-Fi: works and reconnects by itself after a restart, see [wifi.md](wifi.md). With the cable unplugged it switches to Wi-Fi by itself (15 of 15 pings, HTTPS works).
- In its enclosure: passed a 17-minute load, power and Wi-Fi test, see [health.md](health.md). The chip has no temperature sensor.
- Docker works (kernel `-revival-docker1`). First job: home network monitor in a container, deployed by a Gitea runner on the board; Portainer agent on port 9001
- Open: sound, other HDMI modes, a nearly full disk, one unexplained freeze or network dropout with an early 6.18 kernel. Power cuts were tested on 6.18, not on 7.4.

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
