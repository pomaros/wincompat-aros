#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bounded, locked QEMU gate for native AROS Vulkan: lavapipe behind vulkan.hidd.

VulkanTriangle renders through the AROS loader, checks every pixel against the
exact coverage, shows the image in an Intuition window, reads the window back
and repeats the cycle to measure leaks. No Windows code runs.
"""
import argparse
import fcntl
import hashlib
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--build', type=Path, required=True, help='configured AROS build holding vulkan.hidd, lavapipe.hidd and VulkanTriangle')
p.add_argument('--resources', type=Path, default=ROOT / 'artifacts/w-final-coherent-distribution/Resources')
p.add_argument('--out', type=Path, required=True)
p.add_argument('--timeout', type=int, default=600)
p.add_argument('--gdb', type=int)
p.add_argument('--driver', choices=('lavapipe', 'venus'), default='lavapipe',
               help='venus: the Venus driver and its renderer over lavapipe, in one process')
p.add_argument('--component', action='append', default=[], metavar='NAME=PATH',
               help='replace a boot bundle module by a newer build (a diagnostic delta over the image)')
a = p.parse_args()
build, resources, out = a.build.resolve(), a.resources.resolve(), a.out.resolve()
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
target = build / 'bin/apple-aarch64/AROS'
files = {
    'System/Libs/vulkan.hidd': target / 'Devs/Drivers/vulkan.hidd',
    'System/Libs/lavapipe.hidd': target / 'Devs/Drivers/lavapipe.hidd',
    'System/C/VulkanTriangle': target / 'Developer/Debug/Tests/vulkan/VulkanTriangle',
}
if a.driver == 'venus':
    files['System/Libs/venus.hidd'] = target / 'Devs/Drivers/venus.hidd'
    files['System/Libs/venusrenderer.library'] = target / 'Libs/venusrenderer.library'
device = 'Venus' if a.driver == 'venus' else 'llvmpipe'
marker = (r'\[W-GFX\] native device=[^\n]*' + device + r'[^\n]* api=1\.[34]\.\d+ pixels=4096 mismatches=0 window=1 '
          r'window_mismatches=0 sync=1 leak=-?\d+ PASS')
components = dict(c.split('=', 1) for c in a.component)
inputs = {str(path): sha(path) for path in files.values()}
inputs.update({path: sha(Path(path)) for path in components.values()})
for name in ('System.img', 'edk2-aarch64-code.fd'):
    inputs[str(resources / name)] = sha(resources / name)
out.mkdir(parents=True, exist_ok=False)
# Debug sections only: an AROS module is ET_REL and keeps its relocations
staged = out / 'staged'
staged.mkdir()
for dest, path in list(files.items()):
    copy = staged / path.name
    subprocess.run([str(ROOT.parent / 'aros-crosstools/bin/llvm-strip'), '--strip-debug', '-o', str(copy), str(path)], check=True)
    files[dest] = copy
with (out / 'profile.lock').open('w') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    cmd = [str(ROOT.parent / 'pomaros-native/tools/qemu-product-check'), str(out / 'runtime'),
           '--image', str(resources / 'System.img'), '--firmware', str(resources / 'edk2-aarch64-code.fd'),
           '--accel', 'tcg', '--cpus', '2', '--memory', '2048', '--timeout', str(a.timeout),
           '--screenshot',
           *[arg for name, path in components.items() for arg in ('--component', f'{name}={path}')],
           *[arg for dest, path in files.items() for arg in ('--file', f'{dest}={path}')],
           '--run', 'Assign LIBS: VMWORK0:System/Libs ADD',
           '--run', f'SetEnv SYS/Vulkan.default {a.driver}.hidd',
           '--run', 'VMWORK0:System/C/VulkanTriangle',
           '--expect', marker]
    if a.gdb:
        cmd += ['--gdb', str(a.gdb)]
    (out / 'command.json').write_text(json.dumps(cmd, indent=2) + '\n')
    with (out / 'harness.log').open('w') as log:
        run = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=a.timeout + 60)
    vpath = out / 'runtime/verdict.json'
    verdict = json.loads(vpath.read_text()) if vpath.exists() else None
    ok = run.returncode == 0 and verdict and verdict['result'] == 'PASS'
    result = {'result': ('GFX_VENUS_LOOPBACK_AROS_QEMU_PASS' if a.driver == 'venus' else 'GFX_NATIVE_VULKAN_AROS_QEMU_PASS') if ok else 'FAIL', 'exit': run.returncode,
              'runtime_verdict': verdict, 'inputs': inputs,
              'scope': 'Native AROS Vulkan through the loader and lavapipe.hidd; no Windows code'}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(not ok)
