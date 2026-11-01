#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bounded, locked QEMU gate for the resident clipboard service (not Wine)."""
import argparse
import fcntl
import hashlib
import json
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
for name in ('library', 'probe', 'resources', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--gdb', type=int, default=55878)
p.add_argument('--protocol', action='store_true', help='Run Wine wire adapter against the real Native library')
a = p.parse_args()
library, probe, resources, out = (getattr(a, n).resolve() for n in ('library', 'probe', 'resources', 'out'))
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
binary = 'clipboard-protocol-probe' if a.protocol else 'clipboard-service-probe'
marker = (r'\[WCLIPPROTO\] PASS native_provider=1 ownership=1 formats=1 bytes=1 bounds=1 detached=1' if a.protocol else r'\[WCLIPSERVICE\] PASS clients=3 joined=2 contention=1 persistent=1 stale=1 clients_left=0')
inputs = {}
for directory, expected, binary in (
    (library, 'NATIVE_LIBRARY_LINKED_NOT_EXECUTED', 'pomclipboard.library'),
    (probe, 'NATIVE_COMPILED_NOT_EXECUTED', binary),
):
    receipt = directory / 'result.json'
    data = json.loads(receipt.read_text())
    assert data['result'] == expected
    assert sha(directory / binary) == data['binary_sha256']
    for path, digest in data['inputs'].items():
        assert sha(Path(path)) == digest, path
    inputs[str(receipt)] = sha(receipt)
for name in ('System.img', 'edk2-aarch64-code.fd'):
    inputs[str(resources / name)] = sha(resources / name)
out.mkdir(parents=True, exist_ok=False)
with (out / 'profile.lock').open('w') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    cmd = [str(ROOT.parent / 'pomaros-native/tools/qemu-product-check'), str(out / 'runtime'),
           '--image', str(resources / 'System.img'), '--firmware', str(resources / 'edk2-aarch64-code.fd'),
           '--accel', 'tcg', '--cpus', '2', '--timeout', '90', '--gdb', str(a.gdb),
           '--file', 'System/C/' + binary + '=' + str(probe / binary),
           '--file', 'System/Libs/pomclipboard.library=' + str(library / 'pomclipboard.library'),
           '--run', 'VMWORK0:System/C/' + binary + ' VMWork0:System/Libs/pomclipboard.library',
           '--expect', marker]
    (out / 'command.json').write_text(json.dumps(cmd, indent=2) + '\n')
    with (out / 'harness.log').open('w') as log:
        run = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=130)
    vpath = out / 'runtime/verdict.json'
    verdict = json.loads(vpath.read_text()) if vpath.exists() else None
    ok = run.returncode == 0 and verdict and verdict['result'] == 'PASS'
    result = {'result': 'NATIVE_SERVICE_AROS_QEMU_PASS' if ok else 'FAIL', 'exit': run.returncode,
              'runtime_verdict': verdict, 'inputs': inputs,
              'scope': 'Native library and optional Wine wire adapter only; no Windows application or device integration'}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(not ok)
