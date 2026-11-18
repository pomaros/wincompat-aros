#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Build the Linux AArch64 Venus ICD with the AROS display callback.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    printf 'usage: %s MESA-26.2.5.tar.xz NEW-OUTPUT-DIRECTORY [LIBVULKAN.SO.1]\n' "$0" >&2
    exit 2
fi
if [ "$(uname -sm)" != "Linux aarch64" ]; then
    printf 'An AArch64 Linux builder is required.\n' >&2
    exit 2
fi
archive=$(realpath "$1")
output=$2
loader=
if [ "$#" -eq 3 ]; then
    loader=$(realpath "$3")
fi
digest=794b3d1729075dae7ebd47c7283b7ca0cdb5dec668f7f11cc0a5d82f6138a0a5
printf '%s  %s\n' "$digest" "$archive" | sha256sum -c
mkdir "$output"
cd "$output"
tar -xJf "$archive"
(cd mesa-26.2.5 && patch -p1 < "$repo/third_party/mesa-26.2.5-venus-linux-present.diff")
meson setup build mesa-26.2.5 \
    -Dbuildtype=release -Dplatforms= -Dgallium-drivers= -Dvulkan-drivers=virtio \
    -Dvulkan-layers= -Dgles1=disabled -Dgles2=disabled -Dopengl=false \
    -Dglx=disabled -Degl=disabled -Dllvm=disabled -Dbuild-tests=false -Dtools= -Dexpat=disabled
ninja -C build -j "${VENUS_BUILD_JOBS:-2}" src/virtio/vulkan/libvulkan_virtio.so
sha256sum build/src/virtio/vulkan/libvulkan_virtio.so
if [ -n "$loader" ]; then
    python3 "$repo/tools/stage-venus-linux-runtime.py" build/src/virtio/vulkan/libvulkan_virtio.so "$loader" runtime
fi
