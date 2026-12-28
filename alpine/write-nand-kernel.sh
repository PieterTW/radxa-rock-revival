#!/bin/sh
# SPDX-License-Identifier: MIT
# Usage: write-nand-kernel.sh <boot.img> <sha256> <old boot.img> <old sha256>
# Writes a boot image to the NAND's boot partition, reads it back, and restores the old one if that fails.
# Works under 3.0.36 (/dev/mtdblock0) and under 6.18 (/dev/rknand_boot, normally locked). Keep both images on the board.
I=$1; H=$2; OI=$3; OH=$4; D=/dev/mtdblock0; W=/sys/module/rknand/parameters/boot_writable
sum() { head -c "$1" $D | sha256sum | cut -d' ' -f1; }
size() { wc -c < "$1" | tr -d ' '; }
put() { dd if="$1" of=$D bs=16384 conv=notrunc,fsync 2>/dev/null; sync; echo 3 > /proc/sys/vm/drop_caches; }
if [ -e /dev/rknand_boot ]; then
	D=/dev/rknand_boot
	[ "$(cat /sys/block/rknand_boot/size)" = 32768 ] && [ -e $W ] || { echo "unexpected NAND layout, or kernel without boot_writable, stop"; exit 1; }
else
	grep -q '^mtd0: 01000000 .*"boot"' /proc/mtd || { echo "unexpected NAND layout, stop"; exit 1; }
fi
[ "$(sha256sum < "$I" | cut -d' ' -f1)" = "$H" ] && [ "$(sha256sum < "$OI" | cut -d' ' -f1)" = "$OH" ] || { echo "image damaged, nothing written"; exit 1; }
[ "$(head -c 8 "$I")" = 'ANDROID!' ] && [ "$(size "$I")" -lt 16777216 ] || { echo "not a boot image, stop"; exit 1; }
[ "$(sum "$(size "$OI")")" = "$OH" ] || { echo "NAND does not hold the expected old kernel, stop"; exit 1; }
if [ $D = /dev/rknand_boot ]; then trap 'echo 0 > $W' EXIT; echo 1 > $W; fi
put "$I"
if [ "$(sum "$(size "$I")")" = "$H" ]; then echo "WRITTEN AND VERIFIED"; exit 0; fi
echo "readback differs, restoring"; put "$OI"
[ "$(sum "$(size "$OI")")" = "$OH" ] && echo "old kernel restored" || echo "RESTORE FAILED, do not restart"; exit 1
