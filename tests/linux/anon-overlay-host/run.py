#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise private slicing and inject preparation/removal failures."""
import argparse, hashlib, json, subprocess
from pathlib import Path
here = Path(__file__).resolve().parent
root = here.parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
out = a.out.resolve()
out.mkdir(exist_ok=False)
s = (root/'src/linux/mem.c').read_text()
h = (root/'src/linux/host.h').read_text()
def part(start, end):
    return start + s.split(start, 1)[1].split(end, 1)[0]
(out/'actual.inc').write_text(part('struct state_blocks {', '\nstatic int window_of(') + part('static void region_unlink(', '\nstatic void release_region(') + part('static long split_private(', '\nstatic long munmap_held('))
(out/'region.inc').write_text('struct region {' + h.split('struct region {', 1)[1].split('\n};', 1)[0] + '\n};\n')
cmd = ['clang', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I'+str(out), str(here/'test.c'), '-o', str(out/'test')]
b = subprocess.run(cmd, capture_output=True, text=True)
(out/'build.log').write_text(b.stdout+b.stderr)
if b.returncode: raise SystemExit(b.stderr)
r = subprocess.run([str(out/'test')], capture_output=True, text=True, timeout=20)
(out/'output.txt').write_text(r.stdout+r.stderr)
(out/'result.json').write_text(json.dumps({'verdict': 'HOST_PASS' if r.returncode == 0 else 'HOST_FAIL', 'scope': 'slicing preserves neighbours on success/preallocation/removal failure; modeled kernel, not AROS', 'source_sha256': hashlib.sha256(s.encode()).hexdigest()}, indent=2)+'\n')
print(r.stdout+r.stderr, end='')
raise SystemExit(r.returncode)
