# Alpine on the Rock Pro (2026-12-27)

*The first step, with the 3.0 kernel and an SD card. OpenSSH logins work again since Linux 6.18; the rest of the table was not retested. For the current
system see [STATUS.md](STATUS.md), [recovery.md](recovery.md) and [wifi.md](wifi.md).*

Alpine 3.25.1 (armv7) boots from the SD card with our patched 3.0.36 kernel. About 170 MB on disk, 23 MB of memory in use after boot.
Working: Ethernet (DHCP), SSH login and scp, `doas`, `apk`, HTTPS, HDMI 1080p, clock sync, restart. Not tested: NAND, Wi-Fi, sound.

## What a 3.0 kernel breaks, and what we use instead
| Program | Problem | Instead |
|---|---|---|
| OpenSSH server | Login fails: sandbox needs `no_new_privs` (Linux 3.5). `sshd -t` does not show this. | Dropbear + `openssh-sftp-server` |
| chrony | "Failed to load seccomp rules" | busybox ntpd |
| Alpine's `ntpd` service | "Could not set iab": needs ambient capabilities (Linux 4.3) | `alpine/revival-ntpd.initd`, runs ntpd as root |

Expect the same from other programs that sandbox themselves. Always test a real login before switching systems.

## SD card layout
- Partition 1: Radxa's Ubuntu 14.04, kept as fallback. Partition 2: Alpine, 8 GiB from sector 1501184. The rest is free.
- `root=` lives in the parameter block at sector 0x2000. `scripts/set_sd_root.py` changes it and the checksum.
  In Git Bash, set `MSYS_NO_PATHCONV=1` or the `/dev/...` arguments get rewritten.

## Pitfalls
- Set the clock before creating files: OpenRC skipped a new service because its file looked older than the cached service list. Fix: `touch` it, then `rc-update -u`.
- `adduser` in a chroot copies the host's `$SHELL`. Dropbear refuses users whose shell is not in `/etc/shells`.
- `addpart` on this 32-bit system gave the 8 GiB partition a size of zero. A restart fixed it.
