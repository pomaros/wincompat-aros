#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized HOST text framing/Unicode/negative corpus; no AROS runtime claim."""
import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
a = p.parse_args();out = a.out.resolve();out.mkdir(parents=True, exist_ok=False)
compiler = Path(shutil.which('clang')).resolve()
sources = [ROOT / 'src/clipboard/text.c', ROOT / 'tests/clipboard/text.c']
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
inputs = {str(f): sha(f) for f in [*sources, ROOT / 'src/clipboard/text.h', Path(__file__).resolve(), compiler]}
result = {'result': 'FAIL', 'inputs': inputs, 'commands': [], 'compiler': subprocess.check_output([compiler, '--version'], text=True)}
def run(cmd):
    r = subprocess.run([str(x) for x in cmd], capture_output=True, text=True, timeout=60)
    result['commands'].append({'argv': [str(x) for x in cmd], 'exit': r.returncode, 'stdout': r.stdout, 'stderr': r.stderr})
    r.check_returncode()
    return r
try:
    objects = []
    for i, source in enumerate(sources):
        obj = out / ('text-' + str(i) + '.o');objects.append(obj)
        run([compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
             '-I' + str(ROOT / 'src/clipboard'), '-MD', '-MF', out / ('text-' + str(i) + '.d'), '-c', source, '-o', obj])
    run([compiler, '-fsanitize=address,undefined', *objects, '-o', out / 'test'])
    r = run([out / 'test'])
    assert r.stdout == 'PASS clipboard text unicode=1 legacy=1 newline=1 order=1 malformed=1 corpus=20000\n'
    for path, digest in inputs.items():assert sha(Path(path)) == digest, path
    result['binary_sha256'] = sha(out / 'test')
    result['result'] = 'HOST_SANITIZED_TEXT_PASS_NOT_AROS'
except Exception as error:
    result['error'] = str(error)
(out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'])
raise SystemExit(result['result'] == 'FAIL')
