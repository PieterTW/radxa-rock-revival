# Wi-Fi on Linux 7.4

The Rock Pro has a Realtek RTL8723AU (2.4 GHz only) on an internal USB hub, behind the RK3188's USB host port. Bluetooth on the same chip is not set up.

## What was needed
- **USB:** with stock 7.4 the hub never appeared: `usb usb2-port1: connect-debounce failed`. The host port needs about 50 ms after every
  controller reset. Mainline waits in one place only; `kernel/mainline/dwc2-host-only-reset-delay.patch` waits after each reset. The error was
  [reported on this board in 2016](https://lists.infradead.org/pipermail/linux-rockchip/2016-September/012176.html).
  `radxarock-usb-wifi.dtsi` also selects Rockchip's USB settings; whether that is needed as well was not tested separately.
- **Driver:** `rtl8xxxu`, with firmware and radio rules built into the kernel (`build.sh` downloads them).
- **Alpine:** packages `wpa_supplicant` and `iw`, and from `alpine/wifi/`: `set-wifi` in `/usr/local/sbin`, `cable-and-wifi.conf` in `/etc/sysctl.d`.
  In `/etc/network/interfaces`: `auto wlan0`, `iface wlan0 inet dhcp`, `metric 600`.

## Use
`ssh -t <board> doas /usr/local/sbin/set-wifi "network name"` asks for the password, connects, and does so at every start.
Only the key derived from the password is stored, readable by root. That key still opens the network: keep it out of backups that are shared.

## Tested
- Phone hotspot (WPA2, channel 7): connects, no packet loss, internet works, reconnects by itself about 8 s into start-up.
- Cable unplugged while running: switches to Wi-Fi by itself, no loss. Starting without the cable works too. Not tested: speed.

## The Wi-Fi extender
A WPA/WPA2 mixed-mode (TKIP group key) extender refused the login for a while, then accepted it right after the password was entered once more.
Since then: connected both times, also by itself about 20 s into a restart, no packet loss to the router. The likely cause is a mistyped
password: the program can't tell that apart from a bad connection. Not proven, because the extender also answers oddly. It sends its join
reply 2 to 7 times (the hotspot: usually once) and often starts the login seconds late, whatever the password.
Changing the chip's settings made no clear difference: 802.11n off, WPA1/TKIP, short slot, the vendor driver's response rates, SIFS and
Bluetooth coexistence values, crystal trim, lower transmit power.

**Later the same day it stopped receiving**, 19 minutes after a restart, without any message in the system log.
Everything the board sent arrived, the answers did not come back: 96% loss, later 100%. The link still counted as "connected", so nothing
restarted it. Reconnecting, turning the interface off and on, a restart and cutting the board's power did not help; the cable worked all the
time. **Restarting the extender (on for about a year) cured it:** 80 of 80 pings, and the board had rejoined by itself.
Since then `wifi-check` notices such a failure, see [recovery.md](recovery.md).
