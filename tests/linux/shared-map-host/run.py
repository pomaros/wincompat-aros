#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise production shared mapping with modeled kernel reservations."""
import argparse, hashlib, json, subprocess
from pathlib import Path
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
out = a.out.resolve()
if out.exists() or out == ROOT or ROOT in out.parents:
    p.error('use a fresh output directory outside source')
out.mkdir()
s = (ROOT / 'src/linux/mem.c').read_text()
h = (ROOT / 'src/linux/host.h').read_text()
def function(text, start, end):
    return start + text.split(start, 1)[1].split(end, 1)[0]
body = function(s, 'static unsigned kprot(', '\nint mm_init(')
body += function(s, 'static long map_shared(', '\n/* Unmap [addr, end)')
(out / 'actual.inc').write_text(body)
(out / 'region.inc').write_text('struct region {' + h.split('struct region {', 1)[1].split('\n};', 1)[0] + '\n};\n')
r = subprocess.run(['clang', '-O2', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I'+str(out), str(HERE/'test.c'), '-o', str(out/'test')], capture_output=True, text=True, timeout=30)
(out/'build.log').write_text(r.stdout+r.stderr)
if r.returncode: raise SystemExit(r.stderr)
r = subprocess.run([str(out/'test')], capture_output=True, text=True, timeout=30)
(out/'output.txt').write_text(r.stdout+r.stderr)
print(r.stdout, end='')
(out/'result.json').write_text(json.dumps({'result': 'HOST_PASS' if not r.returncode else 'HOST_FAIL', 'scope': 'production map_shared with modeled kernel APIs; not AROS execution or Battle.net performance', 'source_sha256': hashlib.sha256(s.encode()).hexdigest()}, indent=2)+'\n')
raise SystemExit(r.returncode)
