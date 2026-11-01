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
p.add_argument('--import-proof', action='store_true', help='Run real Native worker import into shared service with sequence conflict checks')
p.add_argument('--device', type=Path)
p.add_argument('--device-receipt', type=Path)
p.add_argument('--protocol', action='store_true', help='Run Wine wire adapter against the real Native library')
a = p.parse_args()
library, probe, resources, out = (getattr(a, n).resolve() for n in ('library', 'probe', 'resources', 'out'))
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
if a.import_proof:assert not a.protocol and a.device and a.device_receipt
binary = 'clipboard-import-probe' if a.import_proof else ('clipboard-protocol-probe' if a.protocol else 'clipboard-service-probe')
marker = (r'\[WCLIPPROTO\] PASS native_provider=1 ownership=1 formats=1 bytes=1 bounds=1 detached=1 origin=1 no_feedback=1' if a.protocol else r'\[WCLIPSERVICE\] PASS clients=3 joined=2 contention=1 persistent=1 stale=1 clients_left=0 user_identity=1 generation=1 detach=1 users_left=0 resolve=1 messages=1 messages_left=0 peek=1 activity=1 activities_left=0')
if a.import_proof:marker = r'\[WCLIPIMPORT\] PASS native_read=1 stale_refused=1 lock_refused=1 atomic_replace=1 origin=1 cleared=1 joined=1 clients=0 resources=0'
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
if a.import_proof:
    component = json.loads(a.device_receipt.read_text())
    assert component['result'] == 'AROS_CLIPBOARD_COMPONENT_LINKED_NOT_EXECUTED'
    assert component['binary_sha256'] == sha(a.device)
    for path, digest in component['inputs'].items():assert sha(Path(path)) == digest, path
    inputs[str(a.device.resolve())] = sha(a.device)
    inputs[str(a.device_receipt.resolve())] = sha(a.device_receipt)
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
           *(['--file', 'System/Devs/clipboard.device=' + str(a.device.resolve())] if a.import_proof else []),
           '--run', 'VMWORK0:System/C/' + binary + ' VMWork0:System/Libs/pomclipboard.library' + (' VMWork0:System/Devs/clipboard.device' if a.import_proof else ''),
           '--expect', marker]
    (out / 'command.json').write_text(json.dumps(cmd, indent=2) + '\n')
    with (out / 'harness.log').open('w') as log:
        run = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=130)
    vpath = out / 'runtime/verdict.json'
    verdict = json.loads(vpath.read_text()) if vpath.exists() else None
    ok = run.returncode == 0 and verdict and verdict['result'] == 'PASS'
    result = {'result': ('NATIVE_IMPORT_TRANSACTION_AROS_QEMU_PASS' if a.import_proof else 'NATIVE_SERVICE_AROS_QEMU_PASS') if ok else 'FAIL', 'exit': run.returncode,
              'runtime_verdict': verdict, 'inputs': inputs,
              'scope': ('Native worker/device read and transactional shared-library import; no Windows application execution' if a.import_proof else 'Native library and optional Wine wire adapter only; no Windows application or device integration')}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(not ok)
