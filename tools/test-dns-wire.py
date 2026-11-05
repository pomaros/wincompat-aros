#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized IPv4 Windows serialization and pinned Windows header layouts; no DNS execution."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', required=True, type=Path)
p.add_argument('--wine', required=True, type=Path)
p.add_argument('--cross', required=True, type=Path)
a = p.parse_args()
out, wine, cross = a.out.resolve(), a.wine.resolve(), a.cross.resolve()
if out.exists():
    p.error('use fresh output')
out.mkdir(parents=True)
sources = [root / name for name in ('src/net/dns-wire.c', 'src/net/dns-wire.h',
    'tests/net/dns-wire.c', 'tests/net/windows-layout.c', 'tools/test-dns-wire.py')]
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
inputs = {str(f): sha(f) for f in sources}
receipt = {'result': 'FAIL', 'scope': __doc__, 'inputs': inputs, 'commands': []}
try:
    receipt['wine_commit'] = subprocess.check_output(['git', '-C', str(wine), 'rev-parse', 'HEAD'], text=True).strip()
    commands = [['clang', '-std=c11', '-Wall', '-Wextra', '-Werror', '-g',
        '-fsanitize=address,undefined', str(sources[0]), str(sources[2]), '-o', str(out / 'test')],
        [str(out / 'test')]]
    for target in ('i686-w64-windows-gnu', 'aarch64-w64-windows-gnu'):
        commands.append([str(cross), '--target=' + target, '-std=c11', '-Werror',
            '-I' + str(wine / 'include'), '-I' + str(wine / 'include/msvcrt'),
            '-fsyntax-only', str(sources[3])])
    for i, cmd in enumerate(commands):
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        (out / f'step-{i}.log').write_text(r.stdout + r.stderr)
        receipt['commands'].append({'argv': cmd, 'exit': r.returncode})
        if r.returncode or r.stderr:
            raise RuntimeError(f'step {i} failed')
    if inputs != {str(f): sha(f) for f in sources}:
        raise RuntimeError('inputs changed')
    receipt['result'] = 'HOST_DNS_WIRE_PASS_NOT_NETWORK_EXECUTION'
except Exception as e:
    receipt['error'] = str(e)
(out / 'result.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(receipt['result'], receipt.get('error', ''))
raise SystemExit(receipt['result'] == 'FAIL')
