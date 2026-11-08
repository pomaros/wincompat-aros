#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise the production descriptor table with ASan/UBSan on the host."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--api-include', type=Path, required=True)
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[3]
out = a.out.resolve()
out.mkdir(parents=True, exist_ok=False)
source = Path(__file__).with_name('test.c')
binary = out / 'fdtable-host'
command = ['clang', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
           '-fsanitize=address,undefined', '-I'+str(root/'src/linux'),
           '-I'+str(a.api_include.resolve()), str(source), '-o', str(binary)]
subprocess.run(command, check=True)
r = subprocess.run([str(binary)], capture_output=True, text=True, timeout=15)
(out/'stdout.txt').write_text(r.stdout)
(out/'stderr.txt').write_text(r.stderr)
passed = r.returncode == 0 and 'FDTABLE_HOST PASS' in r.stdout
files = [root/'src/linux/fdtable.c', root/'src/linux/host.h', source,
         a.api_include.resolve()/'aros/apple/restricted.h']
receipt = {'verdict': 'HOST_PASS' if passed else 'FAIL',
           'scope': 'Production descriptor table; not Native/Wine acceptance',
           'command': command, 'exit': r.returncode,
           'inputs': {str(f):hashlib.sha256(f.read_bytes()).hexdigest() for f in files}}
(out/'result.json').write_text(json.dumps(receipt, indent=2)+'\n')
print(json.dumps(receipt))
raise SystemExit(0 if passed else 1)
