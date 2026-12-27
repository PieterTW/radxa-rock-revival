# HDMI on Linux 6.18

The HDMI port sits behind an RK616 (I2C bus 2, address 0x50). Mainline has no driver for it, but its HDMI block matches `inno_hdmi`.
Path: display controller 1 (`vop1`) -> RGB pins -> RK616 LCD0 port -> VIF0 (PLL0) -> HDMI.

- `kernel/mainline/rk616/rk616.c`: DRM bridge driver. `radxarock-hdmi.dtsi`: device tree part.
- `rockchip_vop_reg.c` needs a change for RK3188: `pin_pol` mask 0x7 and `rgb_dclk_pol` at bit 7 (the old kernel sets it to 1).
- The RK616 wants active low syncs on its input, whatever the video mode.

## State on 2026-12-27: no picture yet
- Works: chip answers, monitor detected, EDID read, PLL0 locked, 60 frames per second from the display controller, console on `fb0`.
- The monitor stays empty. The 3.0 kernel from the same card does give a picture, so monitor and cable are fine.
- Register comparison (`scripts/regtool`): HDMI video registers equal. Different: AVI info frame has VIC 0 instead of 16 (our mistake),
  scaler/LVDS/PLL1 on in 3.0, CFGMISC bits 5 and 20, clock gating in the display controller, pin strength (GRF_IO_CON1-3; 3.0 sets SD card fields there).
- Not explained: the board dropped off the network once with this kernel; the logs show no cause.

## Next
`scripts/regtool/hdmi-variants.sh` shows numbers 1-8, one per difference, while someone watches the monitor.
On the card: `/root/hdmitest` (copy to `/tmp`, start `v.sh` as root, stop with `touch /tmp/stop`).
