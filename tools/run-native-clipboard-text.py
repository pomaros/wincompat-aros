#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Run the actual Native clipboard Unicode codec gate in a fresh locked QEMU profile."""
import argparse
import fcntl
import hashlib
import json
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
for name in ('probe', 'resources', 'device', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--gdb', type=int, default=55880)
p.add_argument('--device-receipt', type=Path, help='Explicit rebuilt device component receipt')
a = p.parse_args()
probe, resources, device, out = (getattr(a, n).resolve() for n in ('probe', 'resources', 'device', 'out'))
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
receipt = probe / 'result.json'
evidence = json.loads(receipt.read_text())
assert evidence['result'] == 'NATIVE_COMPILED_NOT_EXECUTED'
assert sha(probe / 'clipboard-text-probe') == evidence['binary_sha256']
for name, digest in evidence['inputs'].items():
    assert sha(Path(name)) == digest, name
if a.device_receipt:
    component = json.loads(a.device_receipt.read_text())
    assert component['result'] == 'AROS_CLIPBOARD_COMPONENT_LINKED_NOT_EXECUTED'
    assert component['binary_sha256'] == sha(device)
    for name, digest in component['inputs'].items():assert sha(Path(name)) == digest, name
else:
    assert evidence['inputs'][str(device)] == sha(device)
package = resources.parent / 'result.json'
assert json.loads(package.read_text())['source_revision'] == evidence['source_commit']
inputs = {str(f): sha(f) for f in (receipt, package, device, resources / 'System.img', resources / 'edk2-aarch64-code.fd')}
if a.device_receipt:inputs[str(a.device_receipt.resolve())] = sha(a.device_receipt)
out.mkdir(parents=True, exist_ok=False)
with (out / 'profile.lock').open('w') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    cmd = [str(ROOT.parent / 'pomaros-native/tools/qemu-product-check'), str(out / 'runtime'),
           '--image', str(resources / 'System.img'), '--firmware', str(resources / 'edk2-aarch64-code.fd'),
           '--accel', 'tcg', '--cpus', '2', '--timeout', '90', '--gdb', str(a.gdb),
           '--file', 'System/C/clipboard-text-probe=' + str(probe / 'clipboard-text-probe'),
           '--file', 'System/Devs/clipboard.device=' + str(device),
           '--run', 'VMWORK0:System/C/clipboard-text-probe VMWork0:System/Devs/clipboard.device',
           '--expect', r'\[WCLIPTEXT\] PASS unit=1 unicode=1 legacy=1 malformed=1 substitutions=2 joined=3 ports=0 requests=0 devices=0']
    (out / 'command.json').write_text(json.dumps(cmd, indent=2) + '\n')
    with (out / 'harness.log').open('w') as log:
        run = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=130)
    vpath = out / 'runtime/verdict.json'
    verdict = json.loads(vpath.read_text()) if vpath.exists() else None
    unchanged = all(sha(Path(name)) == digest for name, digest in inputs.items())
    ok = run.returncode == 0 and verdict and verdict['result'] == 'PASS' and unchanged
    result = {'result': 'NATIVE_TEXT_AROS_QEMU_PASS' if ok else 'FAIL', 'exit': run.returncode,
              'runtime_verdict': verdict, 'inputs': inputs, 'component_delta': bool(a.device_receipt),
              'scope': 'Native Unicode/legacy/malformed device streams with independent joined readers; no Wine/device worker integration'}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(not ok)
