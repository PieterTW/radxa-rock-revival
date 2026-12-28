#!/bin/sh
# SPDX-License-Identifier: MIT
# Show variants 1-8 of the RK616 settings, 10 s each, until /tmp/stop exists (at most 20 minutes)
r() { regtool r $1 $2 >/dev/null; }
m() { regtool m $1 $2 >/dev/null; }
kick() { r 738 0; r 738 1; }
misc() { r 9c 6e020; }
avi() { r 67c 6; a=680; for v in 82 2 d 57 0 8 0 10 0 0 0 0 0 0 0 0 0; do r $a $v; a=$(printf %x $((0x$a + 4))); done; }
pins() { m 200080f8 ffffc00a; m 200080fc ffff10d6; m 20008100 ffffe90f; }
pins_default() { m 200080f8 ffffc001; m 200080fc ffff1056; m 20008100 ffffc904; }
gate() { m 1010e000 80000001; m 1010e090 1; }
router() { r 74 ffff1014; r 78 07ff0344; r 34 0; r 38 90000; r 3c 2c0898; r 40 84000c0; r 44 50465; r 48 4610029
	r 4c 84000c0; r 50 4610029; r 30 1ff0041; r 54 100010; r 64 1000100; r 84 ffff20c0; }
rm -f /tmp/stop; end=$(($(date +%s) + 1200)); round=0
while [ ! -e /tmp/stop ] && [ $(date +%s) -lt $end ]; do
	round=$((round + 1))
	for n in 1 2 3 4 5 6 7 8; do
		[ -e /tmp/stop ] && break
		pins_default; r 30 1ff0000
		echo 4 > /sys/class/graphics/fb0/blank; sleep 1; echo 0 > /sys/class/graphics/fb0/blank
		zcat /tmp/$n.gz > /dev/fb0 2>/dev/null
		case $n in 2) misc;; 3) avi;; 4) pins;; 5) gate;; 6) router;; 7) misc; avi; pins; gate; router;; 8) r 548 0;; esac
		kick; echo "round $round variant $n $(regtool r 6c) $(regtool r 720) $(regtool r 9c)"; sleep 10
	done
done
pins_default; echo ended
