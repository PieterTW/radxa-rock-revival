#!/bin/sh
# SPDX-License-Identifier: MIT
# Write test for the internal NAND under 6.18, run as root from the SD card's system. Everything it writes stays in root/wtest on the NAND.
# test.sh start    start the FTL for writing, check the filesystem and the old files
# test.sh write    write a big file and many small ones, read back from flash
# test.sh check    after a restart (and start): are all files still right?
# test.sh clean    remove the test files
# $L/files.before: sha256sum list of all files, made before the first write
D=/dev/rknand_root; N=/mnt/n; T=$N/root/wtest; L=${L:-/root/nandbackup}
M=/sys/bus/platform/drivers/rknand/10500000.nand-controller/mode
ok() { if [ "$1" = 0 ]; then echo "PASS $2"; else echo "FAIL $2"; exit 1; fi; }
errs() { dmesg | grep -ci "rknand.*I/O error\|prog.*error\|erase.*error\|FtlMapWritePage error\|EXT4-fs error\|ecc error"; }
old() { (cd $N && sha256sum -c $L/files.before 2>/dev/null | grep -v ': OK$' > /tmp/bad); ok $([ -s /tmp/bad ]; [ $? = 1 ]; echo $?) "$(wc -l < $L/files.before) old files unchanged"; }
stream() { openssl enc -aes-128-ctr -K 000102030405060708090a0b0c0d0e0f -iv "$(printf %032x "$1")" -in /dev/zero 2>/dev/null; }
check() {
	echo 3 > /proc/sys/vm/drop_caches
	(cd $T && sha256sum -c sums > /tmp/new 2>&1); ok $? "$(wc -l < $T/sums) test files right after reading from flash"
	old
}
case $1 in
start)
	[ "$(cat $M)" = idle ] || { echo "mode is $(cat $M), restart first"; exit 1; }
	echo rw > $M; ok $? "FTL started, mode $(cat $M)"
	dmesg | grep -i "ftl\|rknand" | tail -12
	ok "$([ "$(cat /sys/block/rknand_boot/ro) $(cat /sys/block/rknand_root/ro)" = "1 0" ]; echo $?)" "boot partition read only, root writable"
	e2fsck -fn $D > /tmp/fsck 2>&1; r=$?; tail -2 /tmp/fsck; ok $r "filesystem clean"
	mkdir -p $N; mount -t ext4 -o noatime $D $N; ok $? mounted
	old ;;
write)
	mkdir -p $T; cd $T || exit 1
	t=$(date +%s); stream 1 | head -c 268435456 > big; sync; echo "256 MB written in $(($(date +%s) - t)) s"
	stream 2 | head -c 8192000 | split -b 4096 -a 3 - s.; sync
	stream 3 | dd of=big bs=4096 count=500 seek=1000 conv=notrunc 2>/dev/null; sync	# overwrite inside
	ls | grep '^s\.' | awk 'NR%3==0' | xargs rm; sync
	sha256sum big s.* > sums; sync
	# compare with what was meant to be written, not only with itself
	a=$( (stream 1 | head -c 4096000; stream 3 | head -c 2048000; stream 1 | head -c 268435456 | tail -c +6144001) | sha256sum | cut -c1-64)
	ok "$([ "$a" = "$(head -1 sums | cut -c1-64)" ]; echo $?)" "big file is what was sent"
	check; echo "errors in the kernel log: $(errs)" ;;
check) check; echo "errors in the kernel log: $(errs)" ;;
clean) rm -rf $T; sync; ls $N/root; df -h $N | tail -1 ;;
umount) umount $N; ok $? unmounted; e2fsck -fn $D > /tmp/fsck 2>&1; r=$?; tail -2 /tmp/fsck; ok $r "filesystem clean" ;;
esac
