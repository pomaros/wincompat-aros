#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build a genuine Windows Winsock IPv4 resolver probe; compilation is not execution."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--wine', type=Path, required=True)
p.add_argument('--toolchain', type=Path, required=True, help='LLVM-MinGW bin directory')
p.add_argument('--refusals', action='store_true', help='build the public API refusal/recovery workload')
a = p.parse_args()
out, wine, tools = a.out.resolve(), a.wine.resolve(), a.toolchain.resolve()
if out.exists():
    p.error('use fresh output')
out.mkdir(parents=True)
sources = [root / 'tests/w-con' / name for name in
           ('winsock-errors.c' if a.refusals else 'winsock-dns.c', 'kernel32-wow64-smoke.def', 'ws2-dns.def')]
sources.append(Path(__file__).resolve())
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
inputs = {str(f): sha(f) for f in sources}
receipt = {'result': 'FAIL', 'scope': __doc__, 'machine': 'x86',
           'inputs': inputs, 'commands': []}
try:
    target, dllmachine = 'i686', 'i386'
    commands = [[str(tools / 'clang'), '--target=' + target + '-w64-windows-gnu',
        '-ffreestanding', '-fno-stack-protector', '-O1', '-I' + str(wine / 'include'),
        '-I' + str(wine / 'include/msvcrt'), '-c', str(sources[0]), '-o', str(out / 'probe.obj')]]
    for source, name in zip(sources[1:3], ('kernel32', 'ws2_32')):
        definition = source
        if a.refusals and name == 'ws2_32':
            definition = out / 'ws2-errors.def'
            definition.write_text(source.read_text() + 'WSAGetLastError@0\n')
        commands.append([str(tools / 'llvm-dlltool'), '-m', dllmachine, '-k', '-d',
                         str(definition), '-l', str(out / (name + '.lib'))])
    commands.extend([[str(tools / 'lld-link'), '/machine:x86',
        '/subsystem:console', '/entry:mainCRTStartup', '/nodefaultlib', '/dynamicbase',
        '/nxcompat', '/timestamp:0', '/out:' + str(out / 'probe.exe'), str(out / 'probe.obj'),
        str(out / 'kernel32.lib'), str(out / 'ws2_32.lib')],
        [str(tools / 'llvm-readobj'), '--file-headers', '--coff-imports', str(out / 'probe.exe')]])
    for i, cmd in enumerate(commands):
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        (out / f'step-{i}.log').write_text(r.stdout + r.stderr)
        receipt['commands'].append({'argv': cmd, 'exit': r.returncode})
        if r.returncode:
            raise RuntimeError(f'step {i} failed')
    if inputs != {str(f): sha(f) for f in sources}:
        raise RuntimeError('inputs changed')
    receipt.update(result='PE_BUILD_PASS_NOT_EXECUTED', binary_sha256=sha(out / 'probe.exe'))
except Exception as e:
    receipt['error'] = str(e)
(out / 'result.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(receipt['result'], receipt.get('error', ''))
raise SystemExit(receipt['result'] == 'FAIL')
