#!/bin/bash
# Build a mainline kernel with appended device tree for the Rock Pro.
# Usage: build.sh <unpacked linux source> ; needs gcc-arm-linux-gnueabihf flex bison bc libssl-dev
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$1"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- KBUILD_BUILD_USER=rock KBUILD_BUILD_HOST=revival
D=arch/arm/boot/dts/rockchip/rk3188-radxarock.dts
# Same network address as before, so the router gives the board the same IP
grep -q local-mac-address $D || sed -i '0,/^&emac {/s//\&emac {\n\tlocal-mac-address = [de ad de ad be ef];/' $D
make -s multi_v7_defconfig
# Keep only Rockchip, drop modules, graphics and sound for a small first kernel
sed -i -E '/^CONFIG_ARCH_(ROCKCHIP|MULTI|MULTIPLATFORM|HAS|WANT|USE|SUPPORTS|SELECT|FLATMEM|SPARSEMEM|OPTIONAL|HAVE|NR|MMAP|DMA|KEEP|BINFMT|32BIT|CLOCKSOURCE|ENABLE)/!s/^(CONFIG_ARCH_[A-Z0-9_]+)=y/# \1 is not set/; s/=m$/=n/' .config
sed -i -E 's/^(CONFIG_(SOC|ARCH)_(OMAP|AM|DRA)[A-Z0-9_]*)=y/# \1 is not set/' .config
printf 'CONFIG_MODULES=n\nCONFIG_DRM=n\nCONFIG_SOUND=n\nCONFIG_MEDIA_SUPPORT=n\n' >> .config
cat "$here/revival.config" >> .config; make -s olddefconfig
grep -E '^CONFIG_[A-Z0-9_]+=' "$here/revival.config" | while read -r l; do grep -qxF "$l" .config || echo "NOT SET: $l"; done
[ "$2" = config ] && exit 0
make -j"$(nproc)" zImage rockchip/rk3188-radxarock.dtb
cat arch/arm/boot/zImage arch/arm/boot/dts/rockchip/rk3188-radxarock.dtb > zImage-dtb
size vmlinux | tail -1; ls -l zImage-dtb; sha256sum zImage-dtb; cat include/config/kernel.release
