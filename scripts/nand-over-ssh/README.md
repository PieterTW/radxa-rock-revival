# Replace the NAND root filesystem over SSH

Used on 2026-12-27 on a Rock Pro, when USB flashing failed. It runs a small system from memory, then overwrites NAND.

Background and reasoning: [docs/nand-over-ssh.md](../../docs/nand-over-ssh.md).
**This erases the board. A power cut during the write can leave it unbootable.** Sizes and checksums are hard-coded for
the Rabian 2018-11-02 Rock Pro image; change them for anything else.

0. Split the image with `scripts/extract_rk.py`. Write `boot.img` to `/dev/mtdblock0` (keep a copy of the old one), verify it by
   reading it back, and reboot: the 2014 kernel lacks `FHANDLE`, which systemd uses.
1. Copy `linuxroot.img` to `/srv/rabian/root.img` on the board. As root, run `1-load-into-memory.sh`; log in `/tmp/ram.log`.
2. Put an **ed25519** public key in `/tmp/ramkey.pub` and run `2-start-memory-ssh.sh`. Log in as root on port 2222.
3. In that session, run `3-replace-nand-root.sh check`, then `go`. It only reboots if the read-back matches.
4. Afterwards: the image ships with shared SSH host keys. Replace them (`ssh-keygen -A`) and change the password.
