# Recovering without help (2026-12-28)

| What goes wrong | What happens | Tested |
|---|---|---|
| Kernel crash | Restarts 20 s later (or by the watchdog), messages kept | `echo c > /proc/sysrq-trigger`: back after 72 s, before the 20 s setting was in place, so by the watchdog |
| Processor core hangs | Kernel treats it as a crash | No |
| System no longer responds | Hardware watchdog restarts it after about 30 s | Paused the program that feeds it: silent after 33 s, back after 67 s |
| Wi-Fi "connected" but dead | `wifi-check` resets it after 3, 10, 30 minutes, then hourly | With a router address that doesn't exist: reset, back in 16 s |

The watchdog was tested by no longer feeding it, not with a real freeze. Reading switched-off parts of the chip, which froze the board
once on an earlier kernel, now only gives a "bus error".

## Parts
- **Kernel:** `radxarock-crash-log.dtsi` keeps 1 MB of memory apart (`ramoops`). It survives a restart, not a power cut. Settings: "After a crash" in `revival.config`.
- `alpine/save-crash-log.start` in `/etc/local.d` (service `local`): after a bad ending, moves the messages to `/var/log/crash`. A normal restart is ignored (tested).
- `alpine/crash.conf` in `/etc/sysctl.d`: Alpine waits 120 s after a crash and hides most messages from the crash log.
- `alpine/wifi/wifi-check` in `/usr/local/sbin`, with `* * * * * /usr/local/sbin/wifi-check` in root's crontab. It resets Wi-Fi, so it can't cure a faulty access point.
- **Clock:** use Alpine's `hwclock` service instead of `swclock`. `swclock` put the clock back to the last clean shutdown after every crash.
