#!/bin/bash
# SPDX-License-Identifier: MIT
# Build a mainline kernel with appended device tree for the Rock Pro.
# Usage: build.sh <unpacked linux source> <rk_ftl_arm_v7.S> [config]; needs gcc-arm-linux-gnueabihf flex bison bc libssl-dev python3
# rk_ftl_arm_v7.S: drivers/rk_nand/ in github.com/rockchip-linux/kernel, branch develop-6.1 (GPL)
set -e
here=$(cd "$(dirname "$0")" && pwd); ftl=$(realpath "$2"); cd "$1"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- KBUILD_BUILD_USER=rock KBUILD_BUILD_HOST=revival
D=arch/arm/boot/dts/rockchip/rk3188-radxarock.dts
# Same network address as before, so the router gives the board the same IP
grep -q local-mac-address $D || sed -i '0,/^&emac {/s//\&emac {\n\tlocal-mac-address = [de ad de ad be ef];/' $D
# Our drivers, patches and device tree parts, once
if [ ! -d drivers/block/rknand ]; then
	for p in "$here"/rk616/*.patch "$here"/rk3188-memory-priority.patch "$here"/dwc2-host-only-reset-delay.patch; do patch -p1 --forward < "$p"; done
	cp "$here/rk616/rk616.c" drivers/gpu/drm/bridge/
	echo 'obj-$(CONFIG_ROCKCHIP_RGB) += rk616.o' >> drivers/gpu/drm/bridge/Makefile
	cat "$here/rk616/radxarock-hdmi.dtsi" "$here/rknand/radxarock-nand.dtsi" "$here/radxarock-usb-wifi.dtsi" \
		"$here/radxarock-crash-log.dtsi" >> $D
	mkdir drivers/block/rknand
	cp "$here"/rknand/{rknand.c,Makefile} drivers/block/rknand/
	python3 "$here/rknand/prepare-ftl.py" "$ftl" drivers/block/rknand/rk_ftl.S > /dev/null
	echo 'obj-y += rknand/' >> drivers/block/Makefile
fi
make -s multi_v7_defconfig
# Keep only Rockchip, drop modules and sound
sed -i -E '/^CONFIG_ARCH_(ROCKCHIP|MULTI|MULTIPLATFORM|HAS|WANT|USE|SUPPORTS|SELECT|FLATMEM|SPARSEMEM|OPTIONAL|HAVE|NR|MMAP|DMA|KEEP|BINFMT|32BIT|CLOCKSOURCE|ENABLE)/!s/^(CONFIG_ARCH_[A-Z0-9_]+)=y/# \1 is not set/; s/=m$/=n/' .config
sed -i -E 's/^(CONFIG_(SOC|ARCH)_(OMAP|AM|DRA)[A-Z0-9_]*)=y/# \1 is not set/' .config
printf 'CONFIG_MODULES=n\nCONFIG_SOUND=n\nCONFIG_MEDIA_SUPPORT=n\n' >> .config
cat "$here/revival.config" >> .config; make -s olddefconfig
grep -E '^CONFIG_[A-Z0-9_]+=' "$here/revival.config" | while read -r l; do grep -qxF "$l" .config || echo "NOT SET: $l"; done
[ "$3" = config ] && exit 0
# Wi-Fi firmware and radio rules, built in because the driver starts before NAND is mounted
F=https://git.kernel.org/pub/scm/linux/kernel/git
mkdir -p fw/rtlwifi
for f in rtl8723aufw_A.bin rtl8723aufw_B.bin rtl8723aufw_B_NoBT.bin; do
	[ -s fw/rtlwifi/$f ] || curl -sfo fw/rtlwifi/$f $F/firmware/linux-firmware.git/plain/rtlwifi/$f
done
for f in regulatory.db regulatory.db.p7s; do [ -s fw/$f ] || curl -sfo fw/$f $F/wens/wireless-regdb.git/plain/$f; done
make -j"$(nproc)" zImage rockchip/rk3188-radxarock.dtb
cat arch/arm/boot/zImage arch/arm/boot/dts/rockchip/rk3188-radxarock.dtb > zImage-dtb
size vmlinux | tail -1; ls -l zImage-dtb; sha256sum zImage-dtb; cat include/config/kernel.release
