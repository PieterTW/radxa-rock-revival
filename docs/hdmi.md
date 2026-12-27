# HDMI on Linux 6.18

The HDMI port sits behind an RK616 (I2C bus 2, address 0x50). Mainline has no driver for it, but its HDMI block matches `inno_hdmi`.
Path: display controller 1 (`vop1`) -> RGB pins -> RK616 LCD0 port -> VIF0 (PLL0) -> HDMI.

- `kernel/mainline/rk616/rk616.c`: DRM bridge driver. `radxarock-hdmi.dtsi`: device tree part.
- `vop-rk3188-pin-polarity.patch`: change to `rockchip_vop_reg.c` for RK3188: `pin_pol` mask 0x7 and `rgb_dclk_pol` at bit 7 (the old kernel sets it to 1).
- The RK616 wants active low syncs on its input, whatever the video mode.

## State on 2026-12-27: works (6.18.71-revival-hdmi3, SD card)
The monitor stayed at "no signal" although chip, EDID, PLL and frame interrupts all looked right. Two board settings differed from Radxa's
3.0 board file (`arch/arm/mach-rk3188/radxa-rock.c`), and register dumps of the RK616 could not show them:

1. **`LCD_EN` (GPIO0_B0) must be low.** Only the Pro has it. Nothing in 6.18 drove it, so it floated high. The picture came right after pulling it low.
   `LCD_CS` (GPIO2_D6, high) was already high, now set explicitly too. Both are GPIO hogs in `radxarock-hdmi.dtsi`.
2. **RK616 supply (ACT8846 REG6, "vdd12") is 1.2 V in the 3.0 board file, 2.5 V in mainline's `rk3188-radxarock.dts`.** Corrected to 1.2 V.
   This alone gave no picture. Whether HDMI also works at 2.5 V was not tested, on purpose.

Also fixed: the AVI info frame had VIC 0 instead of 16, because the driver built it from the mode with changed sync flags.

## Open
- Resolutions other than 1080p, unplugging and replugging the cable, sound.
- **Fixed: artifacts under load.** The display ran out of memory bandwidth while NAND and CPU were busy; the picture in memory was fine.
  `rk3188-memory-priority.patch` sets the priorities of the 3.0 kernel (display highest) early at boot. Clean picture under the same load.
- **Reading registers can freeze the board.** It froze right after reading 0x1012f008 (priority of the unused display controller 0), probably because its clock
  was off. Don't dump registers of unused blocks on a running system.
- One freeze or dropout (about 14:50 UTC, hdmi1 kernel) is not explained. The hardware watchdog is on now, and `/root/netwatch.log` records the network state every 20 s.
- The Ethernet driver logs "restarting stalled EMAC" now and then and recovers.
