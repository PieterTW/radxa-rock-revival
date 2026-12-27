# How we replaced the NAND system over Ethernet, and why

On 2026-12-27 a Radxa Rock Pro overwrote its own operating system while running from memory, controlled over SSH.
Scripts: [scripts/nand-over-ssh](../scripts/nand-over-ssh).

## Why not the normal tools?
| Route | What happened |
|---|---|
| Snapdragon Windows laptop | Rockchip's `rockusb` driver has no ARM64 version |
| x64 laptop, RKBatchTool 1.7 | Never found the board, though Windows did |
| x64 laptop, AndroidTool 2.69 | Never had a fair test: the board had timed out. Also logged a partition size error on this image |
| x64 laptop, AndroidTool 2.3 | Found "One LOADER Device", then "Test Device Fail": every write failed with Windows error 6, and the pipe reset with error 31. Same on a direct port, through a hub, and with driver 5.12 and 4.8 |
| From the SD card system | NAND was not visible there |

We don't know why USB failed. Not tried: maskrom mode, a Linux PC, WinUSB with open-source tools.

What did work: the board still booted its old Linux from NAND, and that kernel could read and write NAND through Rockchip's own flash
driver (`/dev/mtdblock0` boot, `/dev/mtdblock1` root). So the board could do the job itself.

## The problem to solve
You can't safely overwrite the disk a system is running from. So everything needed for the write has to be in memory first:
the tools, an SSH server, and the whole new system. The board has 2 GB of RAM; the 1.9 GB image compresses to 671 MB.

## The steps
1. **Rehearse.** Copy the new root image to free space on the old system, mount it read-only and run its programs with `chroot`.
   This showed that Debian runs, but that the 2014 kernel lacks `FHANDLE`, which systemd uses.
2. **Kernel first.** Back up the boot partition, write Rabian's `boot.img`, read it back, reboot into the *old* system.
   One change at a time: the new kernel was proven before the old system was erased.
3. **Build a system in memory.** A tmpfs with the basic tools, their libraries and a second SSH server on port 2222.
4. **Load the image into memory,** compressed in four parts (one per core), and check it against the original checksum.
   From here the network can drop without harm.
5. **Dry run** of the install script: all checks, no writing.
6. **Write.** Stop services, force the old system read-only, write 1.9 GB (232 s, 8.3 MB/s), read everything back, compare.
7. **Restart only on an exact match.** Otherwise the board stays on, running from memory, so it can be repaired.

## Details that matter
- **Direct I/O** (`oflag=direct`, `iflag=direct`): keeps the write from pushing the running system out of memory, and makes the
  check read from flash instead of cache.
- **Don't mount the new system before rebooting.** The kernel still holds cached data from the old filesystem on that partition.
- **Use `reboot -f`, not the SysRq reset.** A normal kernel restart gives the flash driver a chance to shut down cleanly. We didn't test the alternative.
- **init still runs from the old disk,** so its files are read into memory before the write.
- **SSH keys:** OpenSSH 6.6 only accepts old-style RSA signatures, which modern clients refuse. Use an ed25519 key.
- **The new system looked dead at first** because Rabian ships only RSA and DSA host keys. `-o HostKeyAlgorithms=+ssh-rsa` got in. Then replace the
  host keys, because every Rabian install has the same ones.

## Risks
A power cut during the write can leave the board unable to boot from NAND, and here the USB rescue route didn't work either.
Only do this if the board still boots a system that can write its own flash.
