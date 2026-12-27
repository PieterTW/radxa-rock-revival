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

## NAND from the SD card: does not work yet (2026-12-27)
- Rabian's `boot.img` at sector 0x4000 starts Radxa's Ubuntu SD system fine.
- Its init script only loads the NAND module when `root=` contains `mtd`.
- **Don't load the module by hand on a system running from SD.** It finds the flash and its FTL starts (5.0.18), but it sees `gBootMedia = 4` (1 when
  booted from NAND), treats the SD card as boot media and tries to take over the SD controller in use. It fails with "No such device or address"
  and leaves the kernel unstable (reading `/proc/interrupts` crashes).
- Idea, not tried: run fully from memory with the SD driver unbound, or patch the module so it always uses NAND mode.
- Flash ID: `2c 64 44 4b a9 00` (Micron). Believed to be MLC, which fits the UBI limitation; not checked against a datasheet.
