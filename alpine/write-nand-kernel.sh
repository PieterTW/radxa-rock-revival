#!/bin/sh
# Usage: write-nand-kernel.sh <boot.img> <sha256> <old boot.img> <old sha256>
# Writes a boot image to the NAND's boot partition, reads it back, and restores the old one if that fails.
I=$1; H=$2; OI=$3; OH=$4; D=/dev/mtdblock0
sum() { head -c "$1" $D | sha256sum | cut -d' ' -f1; }
size() { wc -c < "$1" | tr -d ' '; }
put() { dd if="$1" of=$D bs=16384 conv=notrunc,fsync 2>/dev/null; sync; echo 3 > /proc/sys/vm/drop_caches; }
grep -q '^mtd0: 01000000 .*"boot"' /proc/mtd || { echo "unexpected NAND layout, stop"; exit 1; }
[ "$(sha256sum < "$I" | cut -d' ' -f1)" = "$H" ] && [ "$(sha256sum < "$OI" | cut -d' ' -f1)" = "$OH" ] || { echo "image damaged, nothing written"; exit 1; }
[ "$(head -c 8 "$I")" = 'ANDROID!' ] && [ "$(size "$I")" -lt 16777216 ] || { echo "not a boot image, stop"; exit 1; }
[ "$(sum "$(size "$OI")")" = "$OH" ] || { echo "NAND does not hold the expected old kernel, stop"; exit 1; }
put "$I"
if [ "$(sum "$(size "$I")")" = "$H" ]; then echo "WRITTEN AND VERIFIED"; exit 0; fi
echo "readback differs, restoring"; put "$OI"
[ "$(sum "$(size "$OI")")" = "$OH" ] && echo "old kernel restored" || echo "RESTORE FAILED, do not restart"; exit 1
