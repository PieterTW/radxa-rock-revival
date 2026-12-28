# Status (2026-12-28)

## Current state
**The board runs Linux 7.4.0 and Alpine 3.25.1 from its own NAND, no SD card needed.**
- 7.4 is a short-lived stable series: move to 7.5 a few weeks after it appears, or go back to 6.18 (longterm). 6.18.71 is still in `/root/kernels`.
- Works: Ethernet, SSH, HDMI (1080p text console), NAND reading and writing, clean restarts, power cuts while writing (on 6.18 and 7.4), hardware watchdog (tested).
- About 50 MB of memory in use. 6.9 GB free.
- How: [mainline.md](mainline.md), [hdmi.md](hdmi.md), [open-nand-driver.md](open-nand-driver.md). Build: `kernel/mainline/build.sh`.
- Kernels are in `/root/kernels` on the board. Install one with `write-nand-kernel.sh <new> <sha256> <current> <sha256>`: it verifies, and puts the current one back if that fails.
- Rescue: the SD card has its own Alpine and a 7.4 kernel that leaves the NAND alone until told otherwise. Start the NAND with `echo rw > .../mode`
  ([open-nand-driver.md](open-nand-driver.md)), then put back a kernel with `write-nand-kernel.sh`; its `/root/kernels` has all kernels.
  The card also holds a verified image of the whole NAND from before the first write (`/root/nandbackup`). Restoring that is not tested.
- SSH on the NAND system: keys only (`DROPBEAR_OPTS="-w -s"`), no root login. The SD card's own system still allows password login.
- Wi-Fi: works and reconnects by itself after a restart, see [wifi.md](wifi.md). With the cable unplugged it switches to Wi-Fi by itself (15 of 15 pings, HTTPS works).
- In its enclosure: passed a 17-minute load, power and Wi-Fi test, see [health.md](health.md). The chip has no temperature sensor.
- Docker works, see [docker.md](docker.md). Installed kernel: `7.4.0-revival-crashlog1`.
- Recovers by itself from crashes, a hanging system and dead Wi-Fi, see [recovery.md](recovery.md).

## Open
- **Restoring:** the NAND image on the SD card was never restored as a test: that would overwrite a working board.
- **Not set up:** Bluetooth, sound, graphics and video acceleration, infrared, other HDMI modes.
- One freeze or network dropout with an early 6.18 kernel was never explained.

How it got here: [history.md](history.md).
