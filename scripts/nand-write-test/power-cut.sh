#!/bin/sh
# SPDX-License-Identifier: MIT
# Power cut test, run as root: on the SD card's system after "test.sh start", or on the NAND's own system with C=/root/wtest/cut
# power-cut.sh write [max]   write file N, sync, then print "saved N"; every third older file is overwritten, some are deleted
# power-cut.sh check M after the cut and "test.sh start": files up to M (the last "saved" seen on another computer) must be right
C=${C:-/mnt/n/root/wtest/cut}
gen() { openssl enc -aes-128-ctr -K 000102030405060708090a0b0c0d0e0f -iv "$(printf %032x $(($1 * 100000 + $2)))" -in /dev/zero 2>/dev/null | head -c $((4096 + ($1 * 7919 % 400) * 1024)); }
# version of file N once M is saved: 0 deleted, 1 first, 2 overwritten (done while writing N+10)
ver() { if [ $(($1 + 10)) -gt "$2" ]; then echo 1; elif [ $(($1 % 3)) = 0 ]; then echo 2; elif [ $(($1 % 5)) = 0 ]; then echo 0; else echo 1; fi; }
# Without openssl every file would be empty, and "right"
[ "$(gen 1 1 | wc -c)" = 330752 ] || { echo "cannot make test data (openssl missing?)"; exit 1; }
case $1 in
write)
	rm -rf $C; mkdir -p $C; n=0
	while [ $n -lt "${2:-1000000}" ]; do
		n=$((n + 1)); gen $n 1 > $C/$n; o=$((n - 10))
		if [ $o -gt 0 ]; then
			case $(ver $o $n) in 2) gen $o 2 | dd of=$C/$o conv=notrunc 2>/dev/null;; 0) rm $C/$o;; esac
		fi
		sync && echo "saved $n"
	done ;;
check)
	# The board may have come further than the last message shows: E is the newest file, its step was in progress
	E=$(ls $C | sort -n | tail -1); [ "$E" -ge "$2" ] || { echo "WRONG newest file is $E"; exit 1; }
	n=1; good=0; bad=0; cut=0; echo "confirmed up to $2, newest file $E"
	while [ $n -lt "$E" ]; do
		v=$(ver $n $((E - 1))); h=; [ -e $C/$n ] && h=$(sha256sum < $C/$n)
		if [ "$v" = 0 ] && [ -z "$h" ]; then good=$((good + 1))
		elif [ "$v" != 0 ] && [ "$h" = "$(gen $n $v | sha256sum)" ]; then good=$((good + 1))
		elif [ $n = $((E - 10)) ]; then cut=$((cut + 1)); echo "file $n: being changed at the cut"
		elif [ $n -gt "$2" ]; then cut=$((cut + 1)); echo "file $n: not confirmed, not complete"
		else bad=$((bad + 1)); echo "WRONG file $n version $v size $(stat -c %s $C/$n 2>&1)"; fi
		n=$((n + 1))
	done
	echo "right: $good, wrong: $bad, in progress at the cut: $cut" ;;
esac
