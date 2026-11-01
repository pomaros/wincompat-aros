#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Rebuild the posted-read cancellation device, proving baseline ELF equivalence first."""
import argparse
import hashlib
import json
import struct
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
for name in ('sdk-build', 'core', 'baseline-source', 'cross', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args();out = a.out.resolve();out.mkdir(parents=True, exist_ok=False)
build, core, base, cross = (getattr(a, n.replace('-', '_')).resolve() for n in ('sdk-build', 'core', 'baseline-source', 'cross'))
sdk = build / 'bin/apple-aarch64/AROS/Developer';tools = build / 'bin/darwin-aarch64/tools'
objects = build / 'bin/apple-aarch64/gen/workbench/devs/clipboard/clipboard'
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
assert not subprocess.check_output(['git', 'status', '--porcelain'], cwd=core)
assert not subprocess.check_output(['git', 'status', '--porcelain'], cwd=base)
metadata = json.loads((build / 'vm-build-environment.json').read_text())
assert metadata['source_revision'] == subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=base, text=True).strip()
for f in (base / 'workbench/devs/clipboard').iterdir():
    if f.is_file() and f.name not in ('clipboard.c', 'clipboard_intern.h'):
        assert sha(f) == sha(core / 'workbench/devs/clipboard' / f.name)
commands = []
def run(cmd, label):
    commands.append([str(x) for x in cmd]);r = subprocess.run(commands[-1], capture_output=True, text=True, timeout=60)
    (out / (label + '.log')).write_text(r.stdout + r.stderr);r.check_returncode()
def semantic(path):
    data = path.read_bytes();assert data[:6] == b'\x7fELF\x02\x01'
    assert struct.unpack_from('<HH', data, 16) == (1, 183)
    offset = struct.unpack_from('<Q', data, 40)[0];size, count, strings = struct.unpack_from('<HHH', data, 58)
    sections = [struct.unpack_from('<IIQQQQIIQQ', data, offset+i*size) for i in range(count)]
    names = sections[strings];names = data[names[4]:names[4]+names[5]]
    names = [names[x[0]:].split(b'\0')[0].decode() for x in sections]
    allocated = {names[i]: (x[1], x[2], x[5], x[8], hashlib.sha256(bytes(x[5]) if x[1] == 8 else data[x[4]:x[4]+x[5]]).hexdigest()) for i,x in enumerate(sections) if x[2]&2}
    relocs = []
    for section in sections:
        if section[1] != 4:continue
        symbols = sections[section[6]]
        for pos in range(section[4], section[4]+section[5], 24):
            at, info, addend = struct.unpack_from('<QQq', data, pos)
            name, flags, other, index, value, length = struct.unpack_from('<IBBHQQ', data, symbols[4]+(info>>32)*24)
            relocs.append((names[section[7]], at, info&0xffffffff, names[index] if index<len(names) else str(index), value+addend))
    return allocated, sorted(relocs)
result = {'result': 'FAIL', 'commands': commands, 'inputs': {}, 'scope': __doc__}
try:
    common = [cross, '--target=aarch64-unknown-aros', '-O2', '-fno-strict-aliasing', '-fno-asynchronous-unwind-tables', '-fno-common',
              '-Wno-pointer-sign', '-mcmodel=large', '-fno-pic', '-fno-pie',
              '-isystem', sdk / 'include/aros/stdc', '-isystem', sdk / 'include',
              '-include', objects / 'include/clipboard_deflibdefs.h']
    dependencies = {Path(__file__).resolve(), cross, build / 'vm-build-environment.json'}
    for label, source in (('baseline', base), ('fixed', core)):
        folder = source / 'workbench/devs/clipboard'
        run(common + ['-I'+str(folder), '-MD', '-MF', out / (label+'.d'), '-c', folder/'clipboard.c', '-o', out/(label+'.o')], label+'-compile')
        selected = [build/'bin/apple-aarch64/gen/compiler/libinit/libentry.o', objects/'clipboard_start.o', out/(label+'.o'), objects/'clipboard_end.o']
        run([cross, '--target=aarch64-unknown-aros', '-mcmodel=large', '-nostartfiles', '-static', '-B'+str(tools), '-L'+str(sdk/'lib'),
             *selected, '-o', out/('clipboard-'+label+'.device'), '-lamiga'], label+'-link')
        dependencies.update(selected)
        dependencies.update(Path(x) for x in (out/(label+'.d')).read_text().replace(chr(92)+chr(10), '').split(': ',1)[1].split())
    reference = build / 'bin/apple-aarch64/AROS/Devs/clipboard.device'
    before = sha(reference);expected = semantic(reference);actual = semantic(out/'clipboard-baseline.device')
    assert expected == actual, 'baseline allocated sections/relocations differ'
    assert sha(reference) == before
    dependencies.add(reference);dependencies.update(x for x in (sdk/'lib').glob('*.a'))
    result.update(result='AROS_CLIPBOARD_COMPONENT_LINKED_NOT_EXECUTED', baseline_equivalence=True,
                  relocations_checked=len(expected[1]), reference_sha256=before, binary_sha256=sha(out/'clipboard-fixed.device'),
                  core_candidate=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=core, text=True).strip(),
                  source_revision=metadata['source_revision'], inputs={str(f):sha(f) for f in sorted(dependencies)})
except Exception as error:result['error'] = str(error)
(out/'result.json').write_text(json.dumps(result, indent=2)+'\n')
print(result['result'], result.get('error', ''))
raise SystemExit(result['result']=='FAIL')
