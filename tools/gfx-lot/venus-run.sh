#!/bin/bash
# venus-run.sh NAME [extra args] : ARM64 Venus profile under Wine's Vulkan stack (TAG selects the wv-TAG artifacts)
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/../.." || exit 2
export KERNEL_DELTA=${KERNEL_DELTA:-artifacts/w-gfx-kernel} NATIVE_API=35
eval "$(sed -n '/^W=/p;/^CB=/p;/^COMMON=/p;/^ARM=/p' "$HERE/jit-regress.sh")"
T=${TAG:-2}
ARM=("${ARM[@]/artifacts\/w-position-vone-link\/win32u.dll/artifacts/wv-$T-link/win32u.dll}")
name=$1; shift
rm -rf "artifacts/${name:?}"
timeout ${RUN_TIMEOUT:-1800} python3 tools/restricted-vm-diagnostic.py --out "artifacts/$name" "${COMMON[@]}" "${ARM[@]}" \
  --wine-system-dll artifacts/wv-$T-vk/winevulkan.dll \
  --wine-system-dll ../Build/w-con-wine-tools/dlls/vulkan-1/aarch64-windows/vulkan-1.dll \
  --wine-system-dll ../Build/w-gfx-windows-lot/mesa-arm64/src/virtio/vulkan/venusvk.dll \
  --venus-sdk ${VENUS_SDK:-../Build/w-gfx-sdk/bin/apple-aarch64/AROS} "$@" > "artifacts/$name.out" 2>&1
python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(sys.argv[2],d.get('result'),'|',str(d.get('error'))[-300:],'|',d.get('guest_result'))" "artifacts/$name/result.json" "$name"
