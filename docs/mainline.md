# Linux 6.18 from the SD card (experiment, started 2026-12-27)
Goal: see what a current kernel can do on the Rock Pro. NAND keeps the working system.
- Linux 6.18.71, `kernel/mainline/build.sh`, 10 minutes on the Dell. Device tree appended to the kernel, command line fixed in the config.
- Packed with `scripts/pack_boot.py` into the same place on the card (sector 0x4000) as the 3.0.36 kernel. Root is the card's Alpine, partition 2.
- To get the rescue card back: write our 3.0.36 boot image to the same place.
- No HDMI. The NAND controller driver is built in, but not switched on in the device tree.

## Result: boots on the first try (2026-12-27, 18:37)
Rockchip's 2013 SD loader starts Linux 6.18.71 with the card's unchanged Alpine.
- Working: 4 cores, 2 GB RAM, Ethernet, SD card (13.9 MB/s), CPU frequency scaling 312-1608 MHz, clock chip driver, watchdog, LEDs, network time.
- Seccomp works again: a real OpenSSH login, which failed on 3.0, succeeds. chrony not retested.
- Not working or absent: HDMI (no output described), NAND (not switched on). Not tested: USB devices, Wi-Fi, sound. Restart works.

## Serial console
UART2 is a separate 4-pin row between the SD slot and the micro-USB port: `3.3 RX TX GND` (from [Radxa's photo](https://wiki.radxa.com/Rock/uart)).
115200 baud, 3.3 V adapter, cross TX and RX, leave `3.3` unconnected.

## Linux 7.4 (2026-12-28, first on the SD card, then on NAND)
- Built with the same `kernel/mainline/build.sh`; only the kernel command line in `revival.config` changed (`root=/dev/mmcblk0p2`, no `rknand.start`).
- Changes our drivers needed: three renamed functions or types in the DRM code (`rk616.c`), and `jiffies_to_msecs` is no longer a real symbol (`rknand`).
  The sources now build on both 6.18 and 7.4.
- Works: start, Ethernet, HDMI (login prompt seen on the monitor), watchdog service. The NAND write test passed, also after a restart.
- Installed on NAND the same day (7.4.0-revival-nand1); starts without SD card.

## Rebuilt from nothing (2026-12-28)
An empty folder, this repository, and fresh downloads of Linux 7.4 (checksum verified), Rockchip's NAND code and the Wi-Fi firmware:

    curl -fO https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz && tar xf linux-7.4.tar.xz
    curl -fo ftl.S https://raw.githubusercontent.com/rockchip-linux/kernel/develop-6.1/drivers/rk_nand/rk_ftl_arm_v7.S
    bash kernel/mainline/build.sh linux-7.4 ftl.S

It took 15.5 minutes on 8 cores (Debian 13, gcc 14.2). Compared with the kernel running on the board: the same settings apart from the
version name, an identical device tree, no code differences, and an image of exactly the same size. This rebuilt image itself was not started on the board.
