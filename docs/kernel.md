# Our own kernel: plan and constraints (2026-12-27)

Goal: patch Radxa's 3.0.36 kernel (`radxa/linux-rockchip`, branch `radxa-stable-3.0`, `radxa_rock_pro_linux_hdmi_defconfig`).

- **The NAND driver is a precompiled module**, `rk30xxnand-3.0.36+.ko`, found in the initramfs of Rabian's `boot.img`, not in the kernel source.
  It has no symbol versions, so the kernel won't notice an incompatible change. Keep the version string `3.0.36+`, SMP, PREEMPT, and the layout
  of the kernel structures it uses. It imports 78 functions: memory, timers, wait queues, clocks, DMA, IRQ, misc device, reboot notifier.
- It registers a reboot notifier, so restart cleanly (`reboot -f` is fine, a SysRq reset probably isn't).
- The fix for Dirty COW was not found in `mm/memory.c` of the source branch.
- Missing in Rabian's config: `autofs4`, network namespaces and others.
- Test order: SD card first, NAND only when stable.

## Milestone: our own build boots (2026-12-27)
Built from commit `0be96ed4` with Rabian's config and the same compiler (`4.6.x-google 20120106`), in about 3.5 minutes on an 8-thread laptop. See `kernel/build.sh`.
- Booted from SD on the Rock Pro: 4 cores, 2 GB RAM, Ethernet, HDMI 1080p, Wi-Fi module loads. Not tested: Wi-Fi connection, sound, NAND.
- All 78 functions the NAND module imports are exported. Compared with Rabian's kernel, only `bootloader_setup` (display already on at boot) is missing.
- Pack it with `scripts/pack_boot.py`, which recreates Rabian's own `boot.img` exactly, apart from trailing padding.

## SD card layout (Radxa Rock Pro images)
| Sector | Content |
|---|---|
| 0x40 | loader |
| 0x2000 | parameter block |
| 0x4000 | boot image, up to 0xC000 |
| 0xC000 | second boot image |
| 0x10000 | ext4 root partition |

## Patched kernel boots (2026-12-27)
Config `kernel/config-revival`, patch `kernel/patches/0001-*`. Booted from SD: HDMI, Ethernet and the Wi-Fi module as before, no new errors.
- Added: Dirty COW fix (CVE-2016-5195), namespaces (UTS, IPC, PID, network), device cgroup, autofs, squashfs, tmpfs xattr/ACL, `/proc/config.gz`.
- The Dirty COW fix is adapted from upstream and compiled in; it has not been tested against the bug itself.
- Sizes of 23 kernel structures and 8 `task_struct` offsets are identical to the unpatched build. Encouraging for the NAND module, not proof.
- **Not tested with NAND.** Not tested: sound, Wi-Fi connection.
- New kernels can be written to the SD card over SSH while it runs: 8 MiB offset, then read back and reboot.

## NAND from the SD card: does not work yet (2026-12-27)
- Rabian's `boot.img` at sector 0x4000 starts Radxa's Ubuntu SD system fine.
- Its init script only loads the NAND module when `root=` contains `mtd`.
- **Don't load the module by hand on a system running from SD.** It finds the flash and its FTL starts (5.0.18), but it sees `gBootMedia = 4` (1 when
  booted from NAND), treats the SD card as boot media and tries to take over the SD controller in use. It fails with "No such device or address"
  and leaves the kernel unstable (reading `/proc/interrupts` crashes).
- Idea, not tried: run fully from memory with the SD driver unbound, or patch the module so it always uses NAND mode.
- Flash ID: `2c 64 44 4b a9 00` (Micron). Believed to be MLC, which fits the UBI limitation; not checked against a datasheet.

## Why the module fails on SD, and a patch that works (2026-12-27)
Read from the disassembly of `NandInit`:
1. It starts the NAND (`FTLInit`) the same way for every boot media.
2. It then reads the boot media the bootloader left in memory. For 4 or 8 it calls `SdmmcInit`, which takes over the SD controller.
3. If NAND start-up fails, it tries eMMC as well.

`gBootMedia` is not used anywhere else. `scripts/patch_nand_module.py` replaces the two jumps (0x169c8, 0x169d0) with no-ops, so the module takes
its normal NAND path or returns an error. The module stays out of this repo; extract it from Rabian's `boot.img`.

**Tested, read only:** patched module on our patched kernel, Alpine running from SD.
- Both partitions appear, the SD card keeps working, and the board restarts normally afterwards.
- The boot image read from NAND has the same SHA-256 as Rabian's. Debian's file system check is clean and 288 package files match their checksums.
- Read speed 15.4 MB/s. The log still says `gBootMedia = 4`; that is expected.
- Writing works too: Alpine was copied to `linuxroot` with `alpine/install-to-nand.sh`, 641 files compared, 0 different.
- Alpine starts from NAND without the SD card, on the 2018 kernel.
- **Our kernel starts Alpine from NAND**, written with `alpine/write-nand-kernel.sh` from the running NAND system. 48 MB written and read back identical.
