#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitize trusted USER queue activity/ownership checks; optionally compile AROS."""
import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--sdk', type=Path)
p.add_argument('--cross', type=Path)
a = p.parse_args()
assert bool(a.sdk) == bool(a.cross), 'sdk and cross must be supplied together'
out = a.out.resolve();out.mkdir(parents=True, exist_ok=False)
compiler = Path(shutil.which('clang')).resolve()
files = [ROOT / 'src/user/queue-activity.c', ROOT / 'src/user/queue-activity.h',
         ROOT / 'tests/user/queue-activity.c', ROOT / 'src/user/identity.c', ROOT / 'src/user/identity.h', Path(__file__).resolve(), compiler]
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
r = {'result': 'FAIL', 'inputs': {str(f): sha(f) for f in files}, 'commands': []}
def run(cmd):
    cmd = [str(x) for x in cmd]
    v = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    r['commands'].append({'argv': cmd, 'exit': v.returncode, 'stdout': v.stdout, 'stderr': v.stderr})
    v.check_returncode()
try:
    run([compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', '-g',
         '-fsanitize=address,undefined', '-I' + str(ROOT / 'src/user'),
         files[0], files[2], ROOT / 'src/user/identity.c', '-o', out / 'test'])
    run([out / 'test'])
    r['result'] = 'HOST_SANITIZED_PASS_NOT_AROS'
    if a.sdk:
        sdk, cross = a.sdk.resolve(), a.cross.resolve()
        run([cross, '--target=aarch64-unknown-aros', '-O2', '-Wall', '-Wextra', '-Werror',
             '-mcmodel=large', '-ffreestanding', '-isystem', sdk / 'include/aros/stdc',
             '-isystem', sdk / 'include', '-MD', '-MF', out / 'queue-activity.d',
             '-c', files[0], '-o', out / 'queue-activity.o'])
        dependencies = (out / 'queue-activity.d').read_text().replace('\\\n', '').split(': ', 1)[1].split()
        for f in [cross, *map(Path, dependencies)]:r['inputs'][str(f)] = sha(f)
        r['aros_object_sha256'] = sha(out / 'queue-activity.o')
        r['result'] = 'HOST_PASS_AROS_OBJECT_NOT_EXECUTED'
    for f, digest in r['inputs'].items():assert sha(Path(f)) == digest, f
    r['test_sha256'] = sha(out / 'test')
except Exception as e:
    r['result'] = 'FAIL';r['error'] = str(e)
(out / 'result.json').write_text(json.dumps(r, indent=2) + '\n')
print(r['result'])
raise SystemExit(r['result'] == 'FAIL')
