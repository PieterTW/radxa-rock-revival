# Health test in the enclosure (2026-12-28)

Rock Pro in a plastic case with small vents, no heatsink or fan, antenna outside, on Wi-Fi only. Linux 7.4.0 from NAND.
`scripts/health-test/test.sh`: idle 2 min, all four cores at full load 10 min, load on and off every 4 s for 3 min, cool down 2 min.

| | Result |
|---|---|
| Calculations | 11,382 checksums of 8 MB, none wrong |
| Speed | 1.6 GHz in every full-load sample |
| Restarts, kernel errors | none |
| Wi-Fi | 1010 of 1010 pings to the router; median 5 ms, 99% under 117 ms, worst 819 ms; never reconnected |
| Wi-Fi signal | mostly -70 to -74 dBm, lowest -78 |
| Supply | input never seen below 4.0 V, main converters always in range (76,559 checks, from 7.5 min into full load to the end) |
| Heat | power chip below its 120 C warning; case "feels fine" by hand near the end of full load |

## Limits
- **The RK3188 has no temperature sensor:** its datasheet lists none and Rockchip's own kernel returns a fixed 60 C. So the chip's real
  temperature is unknown, and nothing slows it down when hot. The ACT8846 power chip switches off at 160 C.
- `pmic-watch.c` uses the ACT8846's comparator, whose highest threshold is 4.0 V: smaller dips of the 5 V input go unnoticed.
- The driver always reports sent Wi-Fi messages as delivered, so its "failed" counter says nothing. The pings do.
- One run of 17 minutes at room temperature. Not tested: hours of load, a hot day, heavy Wi-Fi traffic, devices on the USB ports.
