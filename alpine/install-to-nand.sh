#!/bin/sh
# SPDX-License-Identifier: MIT
# Copy the running Alpine system (on SD) to the NAND's linuxroot partition. ERASES that partition.
# Needs the patched NAND module to be loaded, see docs/kernel.md. The NAND kernel (mtd0) is not touched.
set -e
D=/dev/mtdblock1; M=/mnt/n
grep -q 'root=/dev/mmcblk0p' /proc/cmdline || { echo "not running from SD, stop"; exit 1; }
grep -q '^mtd1:.*"linuxroot"' /proc/mtd || { echo "NAND not found, stop"; exit 1; }
! grep -q "^$D " /proc/mounts || { echo "NAND is mounted, stop"; exit 1; }
# Features newer than Linux 3.0 must be off
mkfs.ext4 -q -F -L nandroot -N 300000 -E nodiscard,lazy_itable_init=0,lazy_journal_init=0 \
	-O '^metadata_csum,^metadata_csum_seed,^64bit,^orphan_file' $D
mkdir -p $M; mount -t ext4 $D $M
# A bind mount shows only the SD file system, without /proc, /dev and the NAND itself
S=/mnt/src; mkdir -p $S; mount --bind / $S
tar -C $S --exclude './lost+found' --exclude './tmp/*' --exclude './mnt/*' --exclude './var/log/*' -cf - . | tar -C $M -xpf -
mkdir -p $M/proc $M/sys $M/dev $M/run $M/tmp $M/mnt $M/var/log; chmod 1777 $M/tmp
echo '/dev/mtdblock1 / ext4 rw,noatime 0 1' > $M/etc/fstab
sync; umount $M; echo 3 > /proc/sys/vm/drop_caches
mount -t ext4 -o ro $D $M; n=0; bad=0
cd $S; find . -xdev -type f ! -path './tmp/*' ! -path './mnt/*' ! -path './var/log/*' ! -path './etc/fstab' ! -path './root/.ash_history' > /tmp/files
while read -r f; do n=$((n+1)); cmp -s "$f" "$M/$f" || { bad=$((bad+1)); echo "differs: $f"; }; done < /tmp/files
echo "compared $n files, $bad different"; df -h $M | tail -1; cd /; umount $M $S
e2fsck -fn $D 2>&1 | tail -1
