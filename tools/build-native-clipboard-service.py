#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Generate and link the Native clipboard library; compilation is not runtime evidence."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
for name in ('build', 'source', 'cross', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args()
build, source, cross, out = (getattr(a, n).resolve() for n in ('build', 'source', 'cross', 'out'))
out.mkdir(parents=True, exist_ok=False)
sdk = build / 'bin/apple-aarch64/AROS/Developer'
tools = build / 'bin/darwin-aarch64/tools'
code = ROOT / 'src/clipboard'
metadata = json.loads((build / 'vm-build-environment.json').read_text())
revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip()
assert not subprocess.check_output(['git', 'status', '--porcelain'], cwd=source)
assert metadata['source_revision'] == revision
commands = []
def run(cmd):
    commands.append([str(x) for x in cmd])
    r = subprocess.run(commands[-1], capture_output=True, text=True, timeout=60)
    with (out / 'build.log').open('a') as f:
        f.write(r.stdout + r.stderr)
    r.check_returncode()
try:
    for operation in ('writefiles', 'writelibdefs'):
        run([tools / 'genmodule', '-c', code / 'pomclipboard.conf', '-d', out,
             operation, 'pomclipboard', 'library'])
    common = [cross, '--target=aarch64-unknown-aros', '-O2', '-Wall', '-Wextra',
              '-Werror', '-mcmodel=large', '-ffreestanding', '-fno-pic', '-fno-pie',
              '-isystem', sdk / 'include/aros/stdc', '-isystem', sdk / 'include', '-I' + str(code), '-I' + str(out)]
    objects = []
    for src in (code / 'service.c', ROOT / 'src/user/identity.c', ROOT / 'src/user/messages.c', ROOT / 'src/user/queue-activity.c', out / 'pomclipboard_start.c', out / 'pomclipboard_end.c'):
        obj = out / (src.stem + '.o')
        # Generator output has unused ABI parameters and a partial Resident initializer.
        flags = [] if src.parent == code else ['-Wno-unused-parameter', '-Wno-missing-field-initializers']
        run(common + flags + ['-MD', '-MF', out / (src.stem + '.d'), '-c', src, '-o', obj])
        objects.append(obj)
    libraries = ['exec', 'aros', 'autoinit', 'libinit', 'arossupport', 'amiga']
    run([cross, '--target=aarch64-unknown-aros', '-nostartfiles', '-nodefaultlibs',
         '-B' + str(tools), '-L' + str(sdk / 'lib'),
         '-L' + str(cross.parents[1] / 'lib/generic'), *objects,
         '-o', out / 'pomclipboard.library', '-Wl,--start-group',
         *['-l' + n for n in libraries], '-Wl,--end-group', '-lclang_rt.builtins-aarch64'])
    inputs = set(code.iterdir()) | {Path(__file__).resolve(), cross, tools / 'genmodule',
        build / 'vm-build-environment.json', cross.parents[1] / 'lib/generic/libclang_rt.builtins-aarch64.a'}
    inputs.update(sdk / 'lib' / ('lib' + n + '.a') for n in libraries)
    for dep in out.glob('*.d'):
        inputs.update(Path(x) for x in dep.read_text().replace(chr(92) + chr(10), '').split(': ', 1)[1].split())
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    result = {'result': 'NATIVE_LIBRARY_LINKED_NOT_EXECUTED', 'source_commit': revision,
              'binary_sha256': sha(out / 'pomclipboard.library'),
              'inputs': {str(f): sha(f) for f in sorted(inputs)}}
except Exception as e:
    result = {'result': 'FAIL', 'error': str(e)}
result['commands'] = commands
(out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(result['result'] == 'FAIL')
