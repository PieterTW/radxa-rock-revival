#!/bin/sh
# SPDX-License-Identifier: MIT
# 17-minute health test: idle 2 min, all cores 10 min, load jumps 3 min, cool down 2 min. Run as root, detached.
# Checks every calculation, logs CPU speed, work done, Wi-Fi signal and packet loss. Stops at the first wrong result.
O=${1:-/root/health}; W=/run/health; mkdir -p $O $W; rm -f $W/* $O/*
G=$(ip route | awk '/^default/&&!/dead/{print $3; exit}')
dd if=/dev/urandom of=$W/data bs=1M count=8 2>/dev/null; SUM=$(sha256sum < $W/data)
dmesg | wc -l > $W/dm; cat /proc/sys/kernel/random/boot_id > $O/boot_id
worker() { while [ ! -e $W/stop ]; do
	if [ -e $W/go ]; then [ "$(sha256sum < $W/data)" = "$SUM" ] && echo >> $W/n$1 || { echo "WRONG RESULT core job $1 at $(cut -d' ' -f1 /proc/uptime)" >> $O/log; touch $W/stop; }
	else sleep 0.2; fi; done; }
for c in 1 2 3 4; do worker $c & done
ping -c 1010 -i 1 -W 2 $G > $O/ping 2>&1 &
phase() { # name, seconds, mode
	E=$(($(cut -d. -f1 /proc/uptime)+$2)); T=0
	while [ $(cut -d. -f1 /proc/uptime) -lt $E ] && [ ! -e $W/stop ]; do
		case $3 in off) rm -f $W/go;; on) touch $W/go;; jump) [ -e $W/go ] && rm $W/go || touch $W/go;; esac
		[ $3 = jump ] && sleep 4 || sleep 10; T=$((T+1))
		[ $((T%3)) = 0 ] && echo "$1 up=$(cut -d. -f1 /proc/uptime) mhz=$(($(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)/1000)) uV=$(for r in /sys/class/regulator/*; do [ "$(cat $r/name)" = VDD_ARM ] && cat $r/microvolts; done) work=$(cat $W/n? 2>/dev/null | wc -l) $(iw dev wlan0 station dump | awk '/signal:/{s=$2}/tx failed/{f=$3}/beacon loss/{b=$3}/rx bitrate/{r=$3}/connected time/{c=$3}END{print "signal="s,"rxrate="r,"txfail="f,"beaconloss="b,"connected="c}')" >> $O/log
	done; }
phase idle 120 off; phase load 600 on; phase jumps 180 jump; phase cool 120 off
touch $W/stop; sleep 3; wait $! 2>/dev/null; { echo "kernel messages during the test:"; dmesg | tail -n +$(($(cat $W/dm)+1)); echo "DONE"; } >> $O/log; rm -rf $W
