#!/bin/bash
# Usage: fex-d3d12-run.sh NAME [extra args]  (W-GFX D3D12 x64 run under FEX, ARM64EC stack, Venus ARM64EC, API 35)
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/../.." || exit 2
export KERNEL_DELTA=${KERNEL_DELTA:-artifacts/w-gfx-kernel} NATIVE_API=35
export AROS_EC_REFERENCE_IMAGE=$PWD/artifacts/w-jit-ec-graph/before-1.bin
export AROS_EC_OBSERVER_SECONDS=${AROS_EC_OBSERVER_SECONDS:-420}
eval "$(sed -n '/^CB=/p;/^COMMON=/p;/^C=/p;/^X64F=/p' "$HERE/jit-regress.sh")"
B=../Build
ST=$B/w-gfx-x64-stage
EC=()
for d in ucrtbase msvcrt user32 gdi32 win32u advapi32 sechost imm32 apisetschema version setupapi rpcrt4; do EC+=(--wine-system-dll $ST/$d.dll); done
GFX=(--wine-system-dll $ST/vulkan-1.dll --wine-system-dll $ST/winevulkan.dll --wine-system-dll $ST/venusvk.dll --wine-system-dll $ST/d3d12.dll --wine-system-dll $ST/d3d12core.dll --wine-system-dll $ST/dxgi.dll)
# the bootstrap trio and FEX stripped as well: the WORK partition holds about 78 MiB
X64F=(--wine-bootstrap-dll $C/ntdll/aarch64-windows/ntdll.dll --wine-system-dll $C/kernel32/aarch64-windows/kernel32.dll --wine-system-dll $C/kernelbase/aarch64-windows/kernelbase.dll
      --wine-system-dll $B/w-fex-arm64ec-build/Bin/libarm64ecfex.dll --x64-translator fex --wine-arm64ec
      --debugger-script "${FEX_OBSERVER:-tools/inspect-ec-startup.py}")
name=$1; shift
rm -rf "artifacts/${name:?}"
timeout ${RUN_TIMEOUT:-1800} python3 tools/restricted-vm-diagnostic.py --out "artifacts/$name" "${COMMON[@]}" "${X64F[@]}" "${EC[@]}" "${GFX[@]}" \
  --venus-sdk ${VENUS_SDK:-../Build/w-gfx-sdk/bin/apple-aarch64/AROS} "$@" > "artifacts/$name.out" 2>&1
python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(sys.argv[2],d.get('result'),'|',d.get('error'),'|',d.get('guest_result'))" "artifacts/$name/result.json" "$name"
