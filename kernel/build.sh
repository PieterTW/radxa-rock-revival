#!/bin/bash
# SPDX-License-Identifier: MIT
# Build Radxa's 3.0.36 kernel for the Rock Pro. Run on x86-64 Linux with: git build-essential bc lzop perl xz-utils
# Usage: [CONFIG=file] build.sh <work dir> [patch ...]
# Default: config-revival (our features). CONFIG=config-rabian-2018 gives Radxa's original settings.
set -e
here=$(cd "$(dirname "$0")" && pwd); w=$(realpath -m "$1"); shift; patches=(); for p in "$@"; do patches+=("$(realpath "$p")"); done
mkdir -p "$w"; cd "$w"
[ -d tc ] || git clone --depth 1 -b kitkat-release https://github.com/radxa/android-platform-prebuilts-gcc-linux-x86-arm-arm-eabi-4.6.git tc
[ -d linux ] || git clone --depth 1 -b radxa-stable-3.0 https://github.com/radxa/linux-rockchip.git linux
cd linux; for p in "${patches[@]}"; do git apply "$p"; done
export ARCH=arm CROSS_COMPILE="$w/tc/bin/arm-eabi-" LC_ALL=C
cp "$here/${CONFIG:-config-revival}" .config   # must be built inside the source tree, a separate O= folder fails
# The closed NAND module only loads into a kernel called exactly 3.0.36+
(yes "" || true) | make LOCALVERSION=+ oldconfig
make LOCALVERSION=+ KBUILD_BUILD_USER=rock KBUILD_BUILD_HOST=revival -j"$(nproc)" zImage modules
grep -qx '3.0.36+' include/config/kernel.release && echo "OK: arch/arm/boot/zImage"
