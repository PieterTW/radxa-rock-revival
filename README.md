# Radxa Rock Revival

Bringing a 2014 Radxa Rock Pro (Rockchip RK3188, 2 GB RAM, 8 GB NAND) back to life, with help from an AI coding agent (Claude Code).
Goal: a clean, as-current-as-practical Linux system running from the board's internal NAND.

- Where things stand: [docs/STATUS.md](docs/STATUS.md)
- Where the images and tools come from: [docs/downloads.md](docs/downloads.md)
- Write and verify an SD card on Windows: [scripts/write-sd.ps1](scripts/write-sd.ps1)
- How the board replaced its own system over Ethernet, and why: [docs/nand-over-ssh.md](docs/nand-over-ssh.md) ([scripts](scripts/nand-over-ssh))
- Plan for our own kernel: [docs/kernel.md](docs/kernel.md)
- Look inside Rockchip images: [inspect_rk.py](scripts/inspect_rk.py), [extract_rk.py](scripts/extract_rk.py)

Vendor images and tools are not included. Flashing erases the board: read before you run.

## License
Scripts: [MIT](LICENSE). Documentation: [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
Any Linux kernel or U-Boot changes keep the license of the original source (GPL).
