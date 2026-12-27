# Our own kernel: plan and constraints (2026-12-27)

Goal: patch Radxa's 3.0.36 kernel (`radxa/linux-rockchip`, branch `radxa-stable-3.0`, `radxa_rock_pro_linux_hdmi_defconfig`).

- **The NAND driver is a precompiled module**, `rk30xxnand-3.0.36+.ko`, found in the initramfs of Rabian's `boot.img`, not in the kernel source.
  It has no symbol versions, so the kernel won't notice an incompatible change. Keep the version string `3.0.36+`, SMP, PREEMPT, and the layout
  of the kernel structures it uses. It imports 78 functions: memory, timers, wait queues, clocks, DMA, IRQ, misc device, reboot notifier.
- It registers a reboot notifier, so restart cleanly (`reboot -f` is fine, a SysRq reset probably isn't).
- The fix for Dirty COW was not found in `mm/memory.c` of the source branch.
- Missing in Rabian's config: `autofs4`, network namespaces and others.
- Test order: SD card first, NAND only when stable.

## SD card layout (Radxa Rock Pro images)
| Sector | Content |
|---|---|
| 0x40 | loader |
| 0x2000 | parameter block |
| 0x4000 | boot image, up to 0xC000 |
| 0xC000 | second boot image |
| 0x10000 | ext4 root partition |

Test pending: Radxa's Ubuntu SD image with Rabian's `boot.img` at sector 0x4000, to see if NAND is visible when booting from SD.
