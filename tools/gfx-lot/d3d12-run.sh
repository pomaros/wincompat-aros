#!/bin/bash
# Usage: d3d12-run.sh NAME [extra args]  (W-GFX D3D12 ARM64 run over Venus, API 35)
HERE=$(cd "$(dirname "$0")" && pwd)
B=../Build
D3D=(--wine-system-dll $B/w-con-wine-tools/dlls/apisetschema/aarch64-windows/apisetschema.dll
     --wine-system-dll $B/w-gfx-windows-lot/vkd3d-arm64/libs/d3d12/d3d12.dll
     --wine-system-dll $B/w-gfx-windows-lot/vkd3d-arm64/libs/d3d12core/d3d12core.dll
     --wine-system-dll $B/w-gfx-windows-lot/dxvk-arm64/src/dxgi/dxgi.dll
     --wine-system-dll $B/w-con-wine-tools/dlls/version/aarch64-windows/version.dll
     --wine-system-dll $B/w-con-wine-tools/dlls/setupapi/aarch64-windows/setupapi.dll
     --wine-system-dll $B/w-con-wine-tools/dlls/rpcrt4/aarch64-windows/rpcrt4.dll)
name=$1; shift
exec "$HERE/venus-run.sh" "$name" "${D3D[@]}" "$@"
