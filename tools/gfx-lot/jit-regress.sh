#!/bin/bash
# Usage: jit-regress.sh NAME... : runs each named regression profile on $KERNEL_DELTA.
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/../.." || exit 2
export AROS_EC_REFERENCE_IMAGE=$PWD/artifacts/w-xlt-complete-graph-qualified/before-1.bin
CB=${CORE_BUILD:-../Build/wincompat-gui-coherent-candidate}
COMMON=(--coherent --build $CB --resources ${CORE_RESOURCES:-artifacts/w-final-coherent-distribution/Resources} --source ${CORE_SOURCE:-../Build/w-gui-coherent-source} --kernel $CB/bin/apple-aarch64/AROS/boot/apple/Devs/kernel.resource --kernel-delta "${KERNEL_DELTA:-artifacts/w-jit-kernel}" --stage2 $CB/bin/apple-aarch64/gen/arch/aarch64-apple/bootstrap/aros-apple-stage2-test.bin --wine-dispatcher ../Build/w-gui-win32u-source/dlls/ntdll/aros/dispatch_arm64.S --wine-virtual ../Build/w-gui-win32u-source/dlls/ntdll/aros/virtual.c --wine-heap --wine-nls-dir ../Build/w-gui-win32u-source/nls --wine-shared-session --wine-server-transport --wine-server-atoms --wine-server-classes --wine-nls-codepage 20127 --wine-clipboard-library ${CLIPBOARD_LIBRARY:-artifacts/w-final-native-library/pomclipboard.library} --wine-native-api "${NATIVE_API:-34}" --wine-native-clipboard)
W=../Build/w-con-wine-tools/dlls
ARM=(--wine-bootstrap-dll $W/ntdll/aarch64-windows/ntdll.dll --wine-system-dll $W/kernel32/aarch64-windows/kernel32.dll --wine-system-dll $W/kernelbase/aarch64-windows/kernelbase.dll --wine-system-dll artifacts/w-position-vone-link/win32u.dll --wine-system-dll $W/ucrtbase/aarch64-windows/ucrtbase.dll --wine-system-dll $W/user32/aarch64-windows/user32.dll --wine-system-dll $W/gdi32/aarch64-windows/gdi32.dll --wine-system-dll $W/advapi32/aarch64-windows/advapi32.dll --wine-system-dll $W/sechost/aarch64-windows/sechost.dll --wine-system-dll $W/imm32/aarch64-windows/imm32.dll --wine-system-dll $W/msvcrt/aarch64-windows/msvcrt.dll)
E=../Build/w-xlt-wine-ec/dlls
X64=(--wine-bootstrap-dll $E/ntdll/aarch64-windows/ntdll.dll --wine-system-dll $E/kernel32/aarch64-windows/kernel32.dll --wine-system-dll $E/kernelbase/aarch64-windows/kernelbase.dll --wine-system-dll ../Build/w-xlt-box64ec-build/box64ec-prefix/src/box64ec-build/box64ec.dll --wine-arm64ec --debugger-script tools/inspect-ec-startup.py)
C=../Build/w-cpu-wine-ec/dlls
X64P=(--wine-bootstrap-dll $C/ntdll/aarch64-windows/ntdll.dll --wine-system-dll $C/kernel32/aarch64-windows/kernel32.dll --wine-system-dll $C/kernelbase/aarch64-windows/kernelbase.dll --wine-system-dll ../Build/w-cpu-box64ec-build/box64ec-prefix/src/box64ec-build/box64ec.dll --box64ec-evidence docs/desktop/box64ec-patched-build-evidence.json --wine-arm64ec --debugger-script tools/inspect-ec-startup.py)
X64F=(--wine-bootstrap-dll $C/ntdll/aarch64-windows/ntdll.dll --wine-system-dll $C/kernel32/aarch64-windows/kernel32.dll --wine-system-dll $C/kernelbase/aarch64-windows/kernelbase.dll --wine-system-dll ../Build/w-fex-arm64ec-build/Bin/libarm64ecfex.dll --x64-translator fex --wine-arm64ec --debugger-script "${FEX_OBSERVER:-tools/inspect-ec-startup.py}")
for name in "$@"; do
  case $name in
    w-exc-wcon) args=("${ARM[@]}" --wine-process artifacts/w-exc-arm64-pe/console.exe --wine-exceptions);;
    w-exc-wcon-regression) args=("${ARM[@]}" --wine-process artifacts/w-user-query-wcon-pe/console.exe --wine-tls-proof);;
    w-exc-x64) args=("${X64[@]}" --wine-process artifacts/w-exc-x64-pe/console.exe --wine-exceptions);;
    w-exc-xlt-regression) args=("${X64[@]}" --wine-process artifacts/w-xlt-console-pe/console.exe);;
    w-cpu-arm64) args=("${ARM[@]}" --wine-process artifacts/w-cpu-arm64-pe/console.exe --wine-exceptions --wine-cpu 0000);;
    w-cpu-x64) args=("${X64P[@]}" --wine-process artifacts/w-cpu-x64-pe/console.exe --wine-exceptions --wine-cpu "${CPU_MASK:-1fff}");;
    w-fex-xlt) args=("${X64F[@]}" --wine-process artifacts/w-xlt-console-pe/console.exe);;
    w-fex-cpu) args=("${X64F[@]}" --wine-process artifacts/w-cpu-x64-pe/console.exe --wine-exceptions --wine-cpu "${CPU_MASK:-1fff}");;
    w-cpu-x64-unpatched) args=("${X64[@]}" --wine-process artifacts/w-cpu-x64-pe/console.exe --wine-exceptions --wine-cpu 1fff);;
    w-cpu-xlt-regression) args=("${X64P[@]}" --wine-process artifacts/w-xlt-console-pe/console.exe);;
    w-cpu-x64-exceptions) args=("${X64P[@]}" --wine-process artifacts/w-exc-x64-pe/console.exe --wine-exceptions);;
    *) echo "unknown $name"; continue;;
  esac
  case $name in
    w-cpu-x64|w-cpu-xlt-regression|w-cpu-x64-exceptions|w-fex-xlt|w-fex-cpu) export AROS_EC_REFERENCE_IMAGE=$PWD/artifacts/w-jit-ec-graph/before-1.bin;;
    *) export AROS_EC_REFERENCE_IMAGE=$PWD/artifacts/w-xlt-complete-graph-qualified/before-1.bin;;
  esac
  case $name in w-fex-*) export AROS_EC_OBSERVER_SECONDS=420;; *) unset AROS_EC_OBSERVER_SECONDS;; esac
  rm -rf "artifacts/${name:?}"
  timeout 1200 python3 tools/restricted-vm-diagnostic.py --out "artifacts/$name" "${COMMON[@]}" "${args[@]}" >/dev/null 2>&1
  python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(sys.argv[2],d.get('result'),'|',d.get('error'),'|',d.get('guest_result'))" "artifacts/$name/result.json" "$name"
done
