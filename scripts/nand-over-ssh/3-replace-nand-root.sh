#!/bin/bash
# SPDX-License-Identifier: MIT
# Runs inside the in-memory system. "check" only tests; "go" replaces the NAND root filesystem.
exec > >(tee -a /tmp/flash.log) 2>&1
D=/dev/mtdblock1; SIZE=1914699776; MB=1826; W=b1e1583d3ad6bee3b1e2508088d004310c63f82809d9c1ade7e9cc9992db3878
die() { echo "STOPPED: $*"; exit 1; }
img() { for i in 0 1 2 3; do gzip -dc /img/p$i.gz || return 1; done; }
[ "$(stat -c %d /)" != "$(stat -c %d /proc/1/root/)" ] || die "not running from memory"
grep -q '^mtd1: 1de000000 .*"linuxroot"' /proc/mtd || die "unexpected NAND layout"
[ $((MB*1048576)) = $SIZE ] || die "size"
grep -q FHANDLE /dev/null; grep -qw 'T sys_name_to_handle_at' /proc/kallsyms || die "old kernel running"
for i in 0 1 2 3; do gzip -t /img/p$i.gz || die "bad part $i"; done
[ "$(img | sha256sum | cut -d' ' -f1)" = $W ] || die "image in memory does not match"
echo "$(date +%T) image in memory verified"
dd if=$D of=/dev/null bs=1M count=64 iflag=direct 2>&1 | tail -1
[ "$1" = go ] || { echo "CHECK OK, nothing written"; exit 0; }
for j in gdm cups-browsed cups avahi-daemon cron atd bluetooth modemmanager apport rsyslog openvt auto-serial-console tty1 tty2 tty3 tty4 tty5 tty6 systemd-logind upstart-udev-bridge upstart-file-bridge upstart-socket-bridge udev ssh; do timeout 10 initctl stop $j >/dev/null 2>&1; done
for p in 1 $(pidof NetworkManager dbus-daemon dhclient); do awk '$6 ~ /^\//{print $6}' /proc/$p/maps | sort -u | while read f; do cat /proc/1/root$f > /dev/null 2>&1; done; done
sync; echo u > /proc/sysrq-trigger; sleep 3
awk '$1 ~ /mtdblock1|linuxroot|root/ && $2=="/" {print $4}' /proc/1/mounts | grep -qE '^ro(,|$)' || die "old system is still writable, nothing written: $(grep ' / ' /proc/1/mounts)"
echo "$(date +%T) old system read-only, writing"
for try in 1 2; do
  img | dd of=$D bs=1M iflag=fullblock oflag=direct conv=notrunc,fsync 2>&1 | tail -1
  g=$(dd if=$D bs=1M count=$MB iflag=direct 2>/dev/null | sha256sum | cut -d' ' -f1)
  echo "$(date +%T) read back $g"
  [ "$g" = $W ] && { echo "WRITE VERIFIED, restarting"; sleep 4; reboot -f; exit 0; }
  echo "mismatch on try $try"
done
echo "FAILED: board left running from memory, do not power off"
