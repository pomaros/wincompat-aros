#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
#
# Builds the Windows side of W-GFX from pinned sources into OUT:
#   mesa-<arch>/src/virtio/vulkan/venusvk.dll    Venus over the avs transport,
#                                                the host Vulkan of Wine's win32u
#   vkd3d-<arch>/libs/d3d12{,core}/*.dll         vkd3d-proton v3.1, unmodified
#   dxvk-<arch>/src/dxgi/dxgi.dll                DXVK v2.7.1 dxgi, our queue
# for arm64 (ARM64 processes) and arm64ec/arm64x (x64 processes under an
# ARM64EC emulator). Mesa: Build/portssources/mesa-26.0.0.tar.xz plus
# third_party/mesa-26.0.0-venus-windows.diff, the avs guest transport of
# src/guest/venus and the AROS transport of ../aros-core at the last commit
# written for Mesa 26.0.0's renderer interface.
#
# usage: build-gfx-windows.sh OUT [LLVM_MINGW_BIN]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
PROJECT=$(cd "$ROOT/.." && pwd)
OUT=${1:?usage: build-gfx-windows.sh OUT [LLVM_MINGW_BIN]}
TOOLS=${2:-$PROJECT/Build/w-xlt-toolchain/llvm-mingw-20261020-ucrt-macos-universal/bin}
export PATH=$PROJECT/build-venv/bin:$PATH
AVS_CORE=faa3ed9891158d102dfc2687769c793194ba1001
[ -e "$OUT" ] && { echo "fresh output required: $OUT" >&2; exit 2; }
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

cross() { # cross() FILE TRIPLE [EXTRA_ARGS]
    cat > "$1" <<EOF
[binaries]
c = '$TOOLS/$2-clang'
cpp = '$TOOLS/$2-clang++'
ar = '$TOOLS/$2-ar'
strip = '$TOOLS/$2-strip'
windres = '$TOOLS/$2-windres'
widl = '$TOOLS/$2-widl'
pkg-config = '/usr/bin/false'

[properties]
needs_exe_wrapper = true
${3:+
[built-in options]
c_args = [$3]
cpp_args = [$3]
c_link_args = [$3]
cpp_link_args = [$3]
}
[host_machine]
system = 'windows'
cpu_family = 'aarch64'
cpu = 'aarch64'
endian = 'little'
EOF
}
cross "$OUT/arm64.ini" aarch64-w64-mingw32
cross "$OUT/arm64ec.ini" arm64ec-w64-mingw32
cross "$OUT/arm64x.ini" arm64ec-w64-mingw32 "'-marm64x'"

# Mesa's Venus driver
tar -xf "$PROJECT/Build/portssources/mesa-26.0.0.tar.xz" -C "$OUT"
patch -s -d "$OUT/mesa-26.0.0" -p1 < "$ROOT/third_party/mesa-26.0.0-venus-windows.diff"
V=$OUT/mesa-26.0.0/src/virtio/vulkan
cp "$ROOT/src/guest/venus/avs_guest.c" "$ROOT/src/guest/venus/avs_wire.h" "$V/"
mkdir -p "$V/venus"
git -C "$PROJECT/aros-core" show "$AVS_CORE:workbench/libs/virglrenderer/include/venus/avs.h" > "$V/venus/avs.h"
git -C "$PROJECT/aros-core" show "$AVS_CORE:workbench/libs/mesa/vn_renderer_aros.c" > "$V/vn_renderer_aros.c"
# Mesa's ARM64X link needs a preprocessor that takes -marm64x: ARM64EC suffices
# for x64 processes, ARM64 serves ARM64 ones.
for arch in arm64 arm64ec; do
    meson setup --cross-file "$OUT/$arch.ini" -Dbuildtype=release -Dplatforms=windows \
        -Dexpat=disabled -Dgallium-drivers= -Dvulkan-drivers=virtio -Dvulkan-layers= \
        -Dgles1=disabled -Dgles2=disabled -Dopengl=false -Dglx=disabled -Degl=disabled \
        -Dllvm=disabled -Dbuild-tests=false -Dtools= -Dzstd=disabled \
        "$OUT/mesa-$arch" "$OUT/mesa-26.0.0" > "$OUT/mesa-$arch-setup.log"
    ninja -C "$OUT/mesa-$arch" > "$OUT/mesa-$arch-ninja.log"
done

# vkd3d-proton
git clone -q --branch v3.1 --depth 1 --recurse-submodules --shallow-submodules \
    https://github.com/HansKristian-Work/vkd3d-proton.git "$OUT/vkd3d-proton"
for arch in arm64 arm64x; do
    meson setup --cross-file "$OUT/$arch.ini" --buildtype release -Denable_tests=true \
        "$OUT/vkd3d-$arch" "$OUT/vkd3d-proton" > "$OUT/vkd3d-$arch-setup.log"
    ninja -C "$OUT/vkd3d-$arch" > "$OUT/vkd3d-$arch-ninja.log"
done

# DXVK's DXGI
git clone -q --branch v2.7.1 --depth 1 --recurse-submodules --shallow-submodules \
    https://github.com/doitsujin/dxvk.git "$OUT/dxvk"
git -C "$OUT/dxvk" apply "$ROOT/third_party/dxvk-2.7.1-llvm-mingw.diff"
for arch in arm64 arm64x; do
    meson setup --cross-file "$OUT/$arch.ini" --buildtype release -Denable_d3d8=false \
        -Denable_d3d9=false -Denable_d3d10=false -Denable_d3d11=false \
        "$OUT/dxvk-$arch" "$OUT/dxvk" > "$OUT/dxvk-$arch-setup.log"
    ninja -C "$OUT/dxvk-$arch" > "$OUT/dxvk-$arch-ninja.log"
done

shasum -a 256 "$OUT"/mesa-*/src/virtio/vulkan/venusvk.dll "$OUT"/vkd3d-*/libs/d3d12*/d3d12*.dll \
    "$OUT"/dxvk-*/src/dxgi/dxgi.dll | sed "s#$OUT/##" | tee "$OUT/SHA256SUMS"
