# Docker on the Rock Pro

Works since 2026-12-28 with Linux 7.4 and Alpine 3.25 (Docker 29.10, 32-bit ARM `linux/arm/v7` images).

- **Kernel:** the Docker block at the end of `kernel/mainline/revival.config`: resource limits, container networks and nftables, all built in.
- **Size:** the boot image may be 16 MB at most. XZ compression brought it from 15.1 MB (gzip, without Docker) to 12.5 MB (with Docker).
- **Alpine:** `apk add docker docker-cli-buildx docker-cli-compose`, `rc-update add docker default`, `rc-service docker start`.
- **Tested:** internet from a container, a memory limit, building an image on the board (about a minute for a small Python program),
  containers returning after a restart. Two small containers and Docker together: 141 MB of memory in use, 717 MB of the NAND.
- **Images:** many projects have stopped making 32-bit ARM images. Check for `linux/arm/v7` first.
- **Flash wear:** limit container logs (`max-size`, `max-file`) and avoid programs that write all the time.
- Busybox `time` ends with "Illegal instruction" when the measured program fails instantly. That is not a wrong processor type.
