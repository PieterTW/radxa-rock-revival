# Can newer Linux systems run on the 3.0.36 kernel?

Tested 2026-12-27 with `chroot` on the Rock Pro, on Rabian's kernel. This tests programs, not booting.

| System | Result |
|---|---|
| Alpine 3.25.1 | Works: apk installs, Python 3.14 (threads, subprocesses), HTTPS with curl; sshd config test passes |
| Debian 13 (trixie) | Works: apt with security updates, Python 3.13, HTTPS with curl. **systemd's package setup fails**, which also blocks openssh-server |
| Debian 12 (bookworm) | Basic programs and apt start; not tested further |
| Debian 10, Debian 9 | `FATAL: kernel too old` |

- systemd 257 stops at `Failed to take /etc/passwd lock: Invalid argument`. Likely cause: it uses open file description locks, added in Linux 3.15.
- Debian 13 still offers `sysvinit-core` 3.14, and `opensysusers` or `systemd-standalone-sysusers` as possible replacements for that step. Not tried yet.
- Not tested: booting either system, desktop, sound, Wi-Fi, long-term stability.
- A newer system doesn't fix security holes in the kernel itself.
