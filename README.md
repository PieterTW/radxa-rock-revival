# Radxa Rock Revival

A 2014 [Radxa Rock Pro](https://wiki.radxa.com/Rock) (Rockchip RK3188, 2 GB RAM, 8 GB NAND) running **Linux 7.4 and Alpine 3.25 from its own internal NAND**,
no SD card needed. The last official system for it was Debian 8 with Linux 3.0.36.

![Terminal on the board: uname shows Linux 7.4.0, Alpine 3.25.1, a four-core Rockchip processor, a 7.3 GB root file system and no SD card](docs/images/linux-7.4.png)

Done in two days, 27 and 28 December 2026, by a person and an AI coding agent (Claude Code): the person decided, plugged and looked at
the screen; the agent wrote the code, ran the tests and wrote these pages.

## What works
| | |
|---|---|
| Internal NAND | Read and write, starts from it, survives power cuts while writing. [How](docs/open-nand-driver.md) |
| HDMI | 1080p text console, through the RK616 chip. [How](docs/hdmi.md) |
| Ethernet, Wi-Fi | Falls back to Wi-Fi when the cable is unplugged. [How](docs/wifi.md) |
| Docker | With container networks and memory limits. [How](docs/docker.md) |
| Recovery | Restarts after a crash or when the system stops responding, and keeps the last messages. [How](docs/recovery.md) |

The start-up log, with the root file system mounted from the NAND:

![Kernel log: Linux 7.4.0 starts, the NAND driver finds the flash, and the root file system is mounted from it after 2.5 seconds](docs/images/nand-boot.png)

*Both pictures are real output from the board, read over SSH and drawn as a terminal window.*

Not set up: Bluetooth, sound, graphics and video acceleration. Current state and open points: [docs/STATUS.md](docs/STATUS.md).

## Before you try this
**It can leave your board unable to start.** Everything here was tested on exactly one Rock Pro, with Micron NAND (`2c 64 44 4b`). A Rock (2013) or
Rock Lite has different hardware. Flashing erases the board, and Rockchip's USB tools, the usual way back, didn't work for us at all.
- First make an SD card that starts the board, and a full copy of the NAND.
- Never switch on mainline's own NAND driver (`rockchip-nand-controller`) for this flash: it would write its own bad block table to it.
- Sectors 64 to 2047 of the FTL hold the boot loader. Our driver refuses to write there. Keep it that way.

## Build the kernel
On Debian with `gcc-arm-linux-gnueabihf flex bison bc libssl-dev python3 curl patch xz-utils`, about 15 minutes on 8 cores:

    curl -fO https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz && tar xf linux-7.4.tar.xz
    curl -fo ftl.S https://raw.githubusercontent.com/rockchip-linux/kernel/develop-6.1/drivers/rk_nand/rk_ftl_arm_v7.S
    bash kernel/mainline/build.sh linux-7.4 ftl.S

The result, `linux-7.4/zImage-dtb`, goes into a Rockchip boot image with [`scripts/pack_boot.py`](scripts/pack_boot.py), which needs an existing
`boot.img` for this board: [`extract_rk.py`](scripts/extract_rk.py) takes it out of [Radxa's image](docs/downloads.md).
The settings in `revival.config` start from NAND; the comment there says what to change for an SD card.

## How we got there
There is no installer: these are the steps in the order we took them. Read them all before you start.
1. [Replace the system on the NAND over the network](docs/nand-over-ssh.md), because USB flashing failed ([scripts](scripts/nand-over-ssh)).
2. [Patch and build the old 3.0.36 kernel](docs/kernel.md), and find out [what newer systems need](docs/newer-systems.md).
3. [Start Alpine from an SD card](docs/alpine.md), then copy it to the NAND ([script](alpine/install-to-nand.sh)).
4. [Start a current kernel](docs/mainline.md), first from the SD card.
5. [Get the NAND working](docs/open-nand-driver.md) with the source of Rockchip's own translation layer, and [test it](scripts/nand-write-test).
6. [Write the new kernel to the NAND](alpine/write-nand-kernel.sh): it verifies, and puts the old one back if that fails.
7. [Wi-Fi](docs/wifi.md), [a load and heat test in the case](docs/health.md), [Docker](docs/docker.md), [recovery](docs/recovery.md).

The very first stage, with Debian 8, is in [docs/history.md](docs/history.md).

## Useful beyond this board
- [`dwc2-host-only-reset-delay.patch`](kernel/mainline/dwc2-host-only-reset-delay.patch): USB host port that never connects (`connect-debounce failed`) on RK3188.
- [`kernel/mainline/rknand`](kernel/mainline/rknand): Rockchip's NAND translation layer as a small driver for Linux 6.18 and 7.4, with write protection.
- [`kernel/mainline/rk616`](kernel/mainline/rk616): HDMI bridge driver for the RK616.

None of these have been reviewed by the Linux developers.

## License
- Everything in `kernel/mainline` and `kernel/patches`, except the two build scripts: [GPL-2.0](LICENSES/GPL-2.0.txt), like the kernel it changes.
- Scripts and tools, `alpine/` and `scripts/`: [MIT](LICENSE).
- Documentation: [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Vendor images and tools are not included. Not affiliated with Radxa or Rockchip.
