#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the diagnostic reader against the selected SDK's private FD ABI."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--sdk', type=Path, required=True, help='SDK build root with vm-build-environment.json')
p.add_argument('--core', type=Path, required=True)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--cross', type=Path, required=True)
a = p.parse_args()
sdk_root = a.sdk.resolve(strict=True)
core = a.core.resolve(strict=True)
out = a.out.resolve()
out.mkdir(parents=True, exist_ok=True)
sdk = sdk_root / 'bin/apple-aarch64/AROS/Developer'
revision = json.loads((sdk_root / 'vm-build-environment.json').read_text())['source_revision']
include = out / 'include'
include.mkdir(exist_ok=True)
headers = {}
for name in ['compiler/crt/posixc/__fdesc.h', 'workbench/libs/fd/fd_private.h']:
    data = subprocess.run(['git', '-C', str(core), 'show', revision + ':' + name],
                          check=True, capture_output=True).stdout
    target = include / Path(name).name
    target.write_bytes(data)
    headers[name] = hashlib.sha256(data).hexdigest()
source = Path(__file__).with_name('native-log-copy.c').resolve()
cross = a.cross.resolve(strict=True)
command = [str(cross / 'bin/clang'), '--target=aarch64-unknown-aros', '-O2', '-g',
           '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-mcmodel=large',
           '-fno-pic', '-fno-pie', '-I' + str(include)]
for directory in ['include/aros/posixc', 'include/aros/stdc', 'include']:
    command += ['-isystem', str(sdk / directory)]
command += ['-nostartfiles', '-nodefaultlibs',
            '-B' + str(sdk_root / 'bin/darwin-aarch64/tools'),
            '-L' + str(sdk / 'lib'), '-L' + str(cross / 'lib/generic'),
            str(sdk / 'lib/startup.o'), str(source), '-o', str(out / 'FDLogCopy'),
            '-Wl,--start-group', '-lposixc', '-lstdcio', '-lstdc', '-ldos', '-lexec',
            '-laros', '-lautoinit', '-llibinit', '-lutility', '-lamiga', '-larossupport',
            '-Wl,--end-group', '-lclang_rt.builtins-aarch64']
result = subprocess.run(command, capture_output=True, text=True)
(out / 'build.log').write_text(result.stdout + result.stderr)
result.check_returncode()
receipt = {'sdk_source_revision': revision, 'headers': headers, 'command': command,
           'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
           'binary_sha256': hashlib.sha256((out / 'FDLogCopy').read_bytes()).hexdigest(),
           'scope': 'Compilation only; actual Native copy and cursor restoration need runtime receipts.'}
(out / 'build.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(receipt['binary_sha256'])
