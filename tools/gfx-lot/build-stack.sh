#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
#
# Builds what gfx-lot.sh runs, from the pinned sources and our queues. Needs
# Build/w-gfx-wine-source: wine-aros's patches/series replayed on Wine 11.0
# (wine-aros docs/DEVELOPMENT.md). TAG names the artifacts, as in venus-run.sh.
# usage: build-stack.sh [TAG]
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); cd "$ROOT/../wine-aros"
T=${1:-2}; A=../wincompat-aros/artifacts; W=../Build/w-gfx-wine-source; TN=../Build/w-con-wine-tools; TE=../Build/w-cpu-wine-ec
MG=../Build/w-xlt-toolchain/llvm-mingw-20261020-ucrt-macos-universal/bin; ST=../Build/w-gfx-x64-stage; F=../Build/w-gfx-windows-lot
[ -e "$F" ] || bash "$ROOT/tools/build-gfx-windows.sh" "$F"
# ARM64 programs
python3 tools/build-guest-win32u-module.py --wine $W --generated-include $TN/include --widl $TN/tools/widl/widl \
  --freetype-source ../references/freetype-wincompat --freetype-build $A/w-gui-freetype-reproducible/build --out $A/wv-$T-module
python3 tools/link-guest-win32u.py --wine $W --objects $A/wv-$T-module --wine-tools $TN --out $A/wv-$T-link
python3 tools/build-guest-winevulkan.py --wine $W --wine-tools $TN --generated-include $TN/include \
  --win32u-def $A/wv-$T-link/win32u.def --llvm-mingw-bin $MG --out $A/wv-$T-vk
(cd $TN && PATH=$PWD/../w-xlt-toolchain/llvm-mingw-20261020-ucrt-macos-universal/bin:/opt/homebrew/opt/llvm/bin:$PATH /opt/homebrew/bin/gmake -j4 dlls/vulkan-1/aarch64-windows/vulkan-1.dll)
# x64 programs: ARM64X Wine modules, ARM64EC Venus, debug-stripped for the WORK partition
X=$T-x
python3 tools/build-guest-win32u-module.py --wine $W --generated-include $TN/include --widl $TN/tools/widl/widl --target aarch64-windows --out $A/wv-$X-a64
python3 tools/build-guest-win32u-module.py --wine $W --generated-include $TN/include --widl $TN/tools/widl/widl --target arm64ec-windows --out $A/wv-$X-ec
python3 tools/link-guest-win32u.py --wine $W --objects $A/wv-$X-ec --wine-tools $TE --target arm64ec-windows --native-objects $A/wv-$X-a64 --llvm-mingw-bin $MG --out $A/wv-$X-xlink
python3 tools/build-guest-winevulkan.py --wine $W --wine-tools $TE --generated-include $TN/include --win32u-def $A/wv-$X-xlink/win32u.def --target aarch64-windows --llvm-mingw-bin $MG --out $A/wv-$X-vkn
python3 tools/build-guest-winevulkan.py --wine $W --wine-tools $TE --generated-include $TN/include --win32u-def $A/wv-$X-xlink/win32u.def --target arm64ec-windows --native-objects $A/wv-$X-vkn --llvm-mingw-bin $MG --out $A/wv-$X-vkx
(cd $TE && PATH=$PWD/../w-xlt-toolchain/llvm-mingw-20261020-ucrt-macos-universal/bin:/opt/homebrew/opt/llvm/bin:$PATH /opt/homebrew/bin/gmake -j4 dlls/vulkan-1/aarch64-windows/vulkan-1.dll)
for f in $A/wv-$X-xlink/win32u.dll $A/wv-$X-vkx/winevulkan.dll $TE/dlls/vulkan-1/aarch64-windows/vulkan-1.dll \
         $F/mesa-arm64ec/src/virtio/vulkan/venusvk.dll $F/vkd3d-arm64x/libs/d3d12/d3d12.dll $F/vkd3d-arm64x/libs/d3d12core/d3d12core.dll $F/dxvk-arm64x/src/dxgi/dxgi.dll; do
    cp -f "$f" $ST/; $MG/llvm-strip --strip-debug "$ST/$(basename "$f")"
done
