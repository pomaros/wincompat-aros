#!/bin/bash
# gfx-batch.sh BATCH : the goal's single lot on the final stack (API 35, w-gfx-kernel delta).
# Sequential pairs; each run's result.json is collected into artifacts/BATCH/evidence.json.
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/../.." || exit 2
S=$HERE
B=${1:?batch name}; mkdir -p "artifacts/$B"; ST=../Build/w-gfx-x64-stage; W=../Build/w-con-wine-tools/dlls
ADAPTER='Virtio-GPU Venus (llvmpipe (LLVM 20.1.0, 128 bits))'
export KERNEL_DELTA=artifacts/w-gfx-kernel NATIVE_API=35; unset AROS_VM_TIMEOUT AROS_VM_LINGER
log(){ echo "[$(date +%H:%M:%S)] $*" | tee -a "artifacts/$B/batch.log"; }
result(){ python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(d.get('result'),str(d.get('guest_result') or d.get('error'))[-160:])" "artifacts/$1/result.json" 2>&1 | tail -1; }
boot_stalled(){ # a boot that froze in the firmware never reached AROS: not a verdict on the stack
  [ -f "artifacts/$1/runtime/firmware.log" ] && ! /usr/bin/grep -a -q AROSBOOTAA64 "artifacts/$1/runtime/firmware.log"; }
run(){ # run NAME CMD... : one retry when the firmware froze before AROS, recorded in the log
  local n=$1; shift; log "start $n"; ( "$@" >/dev/null 2>&1 )
  if boot_stalled "$n"; then log "firmware boot stall $n: retry"; ( "$@" >/dev/null 2>&1 ); fi
  log "end $n: $(result "$n")"
}
# 1. native Vulkan gate
run $B-native python3 tools/run-gfx-native.py --build ../Build/w-gfx-sdk --component posixc.library=$PWD/../Build/w-gfx-sdk/bin/apple-aarch64/AROS/Libs/posixc.library --component task.resource=$PWD/../Build/w-gfx-sdk/bin/apple-aarch64/AROS/Devs/task.resource --out artifacts/$B-native &
# 2. Windows Vulkan ARM64
run $B-vktri $S/venus-run.sh $B-vktri --wine-system-dll $W/apisetschema/aarch64-windows/apisetschema.dll --wine-process artifacts/w-gfx-vktri-pe/vktri.exe --wine-console-text "[W-GFX] wine venus device=$ADAPTER api=1.4.334 pixels=4096 mismatches=0 sync=1 cycles=3 PASS" --wine-console-threads 0 &
wait
# 3. D3D12 ARM64 offscreen + window
run $B-d3d12 $S/d3d12-run.sh $B-d3d12 --wine-process artifacts/w-gfx-d3d12tri-pe/d3d12tri.exe --wine-console-text "[W-GFX] d3d12 arm64 adapter=$ADAPTER pixels=4096 mismatches=0 sync=1 released=1 cycles=3 PASS" --wine-console-threads 12 &
run $B-d3d12win $S/d3d12-run.sh $B-d3d12win --wine-system-dll $W/ole32/aarch64-windows/ole32.dll --wine-system-dll $W/combase/aarch64-windows/combase.dll --wine-system-dll $W/coml2/aarch64-windows/coml2.dll --wine-process artifacts/w-gfx-d3d12win-pe/d3d12win.exe --wine-console-text "[W-GFX] d3d12 arm64 window adapter=$ADAPTER pixels=4096 mismatches=0 sync=1 released=1 cycles=3 window_crc=f02bc465 PASS" --wine-console-threads 18 --wine-window-crc f02bc465 &
wait
# 4. D3D12 x64 under FEX, offscreen + window
run $B-x64 $S/fex-d3d12-run.sh $B-x64 --wine-process artifacts/w-gfx-d3d12tri-x64-pe/d3d12tri.exe --wine-console-text "[W-GFX] d3d12 x64 adapter=$ADAPTER pixels=4096 mismatches=0 sync=1 released=1 cycles=3 PASS" --wine-console-threads 12 &
run $B-x64win $S/fex-d3d12-run.sh $B-x64win --wine-system-dll $ST/ole32.dll --wine-system-dll $ST/combase.dll --wine-system-dll $ST/coml2.dll --wine-process artifacts/w-gfx-d3d12win-x64-pe/d3d12win.exe --wine-console-text "[W-GFX] d3d12 x64 window adapter=$ADAPTER pixels=4096 mismatches=0 sync=1 released=1 cycles=3 window_crc=f02bc465 PASS" --wine-console-threads 18 --wine-window-crc f02bc465 &
wait
# 5. regressions: ARM64, Box64EC, FEX x64, on the same kernel delta
run w-cpu-arm64 $S/jit-regress.sh w-cpu-arm64 &
run w-cpu-x64 $S/jit-regress.sh w-cpu-x64 &
wait
run w-exc-wcon $S/jit-regress.sh w-exc-wcon &
run w-fex-xlt $S/jit-regress.sh w-fex-xlt &
wait
run w-fex-cpu $S/jit-regress.sh w-fex-cpu &
run w-cpu-xlt-regression $S/jit-regress.sh w-cpu-xlt-regression &
wait
python3 - "$B" <<'PY'
import json,sys,glob,os
b=sys.argv[1]; ev={}
for d in sorted(glob.glob(f'artifacts/{b}-*/result.json'))+[f'artifacts/{n}/result.json' for n in ('w-cpu-arm64','w-exc-wcon','w-cpu-x64','w-cpu-xlt-regression','w-fex-xlt','w-fex-cpu')]:
    try: r=json.load(open(d)); ev[d.split('/')[1]]={k:r.get(k) for k in ('result','guest_result','error')}
    except Exception as e: ev[d]={'error':str(e)}
json.dump(ev,open(f'artifacts/{b}/evidence.json','w'),indent=1); print(json.dumps(ev,indent=1))
PY
