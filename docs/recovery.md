# Recovering without help (2026-12-28)

| What goes wrong | What happens | Tested |
|---|---|---|
| Kernel crash | Restarts 20 s later (or by the watchdog), messages kept | `echo c > /proc/sysrq-trigger`: back after 72 s, before the 20 s setting was in place, so by the watchdog |
| Processor core hangs | Kernel treats it as a crash | No |
| System no longer responds | Hardware watchdog restarts it after about 30 s | Paused the program that feeds it: silent after 33 s, back after 67 s |
| Wi-Fi "connected" but dead | `wifi-check` resets it after 3, 10, 30 minutes, then hourly | With a router address that doesn't exist: reset, back in 16 s |

The watchdog was tested by no longer feeding it, not with a real freeze. Reading switched-off parts of the chip, which froze the board
once on an earlier kernel, now only gives a "bus error".

## Power cuts (Linux 7.4, running from the NAND it writes to)
`scripts/nand-write-test/power-cut.sh`: write a file, sync, report it to another computer, and so on. The plug was pulled after 456, 275 and 1564 files.
Every confirmed file was right. The 2,349 system files and the boot partition were unchanged (one file differed: it had been edited during the test).
Ext4 recovered its journal by itself each time, and a full `e2fsck` afterwards found nothing.

## Parts
- **Kernel:** `radxarock-crash-log.dtsi` keeps 1 MB of memory apart (`ramoops`). It survives a restart, not a power cut. Settings: "After a crash" in `revival.config`.
- `alpine/save-crash-log.start` in `/etc/local.d` (service `local`): after a bad ending, moves the messages to `/var/log/crash`. A normal restart is ignored (tested).
- `alpine/crash.conf` in `/etc/sysctl.d`: Alpine waits 120 s after a crash and hides most messages from the crash log.
- `alpine/wifi/wifi-check` in `/usr/local/sbin`, with `* * * * * /usr/local/sbin/wifi-check` in root's crontab. It resets Wi-Fi, so it can't cure a faulty access point.
- **Clock:** `alpine/board-clock.initd` as `/etc/init.d/board-clock` in the `boot` runlevel, instead of `swclock` or `hwclock`; hourly `board-clock save` from cron.
  The clock chip is right after a crash, but empty after a power cut. `swclock` put the time back to the last clean shutdown after every crash,
  `hwclock` started in 1970 after a power cut. `board-clock` was tested after a power cut, not yet after a crash.
