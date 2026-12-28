#!/bin/sh
# SPDX-License-Identifier: MIT
# Usage: write-sd-kernel.sh <boot.img> <sha256> ; run on the system on the SD card. Writes sector 0x4000, reads back.
I=$1; H=$2; D=/dev/mmcblk0; N=$(wc -c < "$I" | tr -d ' ')
[ "$(sha256sum < "$I" | cut -d' ' -f1)" = "$H" ] || { echo "transfer damaged, nothing written"; exit 1; }
[ "$(cat /sys/block/mmcblk0/size)" = 121536512 ] && [ "$(cat /sys/block/mmcblk0/mmcblk0p1/start)" = 65536 ] || { echo "not the expected card"; exit 1; }
[ "$N" -le 16777216 ] && [ "$(head -c 8 "$I")" = 'ANDROID!' ] || { echo "not a usable boot image"; exit 1; }
[ "$(dd if=$D bs=512 skip=16384 count=1 2>/dev/null | head -c 8)" = 'ANDROID!' ] || { echo "no boot image on the card"; exit 1; }
dd if="$I" of=$D bs=1M seek=8 conv=notrunc,fsync 2>/dev/null; sync; echo 3 > /proc/sys/vm/drop_caches
[ "$(dd if=$D bs=1M skip=8 count=16 2>/dev/null | head -c "$N" | sha256sum | cut -d' ' -f1)" = "$H" ] && echo "WRITTEN AND VERIFIED" || { echo "READBACK BAD"; exit 1; }
