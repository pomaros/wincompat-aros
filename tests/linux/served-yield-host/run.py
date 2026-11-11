#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check the production served dispatch boundary with a scheduler spy."""
import argparse, hashlib, json, subprocess
from pathlib import Path

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--out', type=Path, required=True)
out = parser.parse_args().out.resolve()
out.mkdir(exist_ok=False)
source = (here.parents[2] / 'src/linux/host.c').read_text()
start = source.rindex('static int serve_call(void *context, unsigned char bytes[256])')
actual = source[start:source.index('/* The periodic report:', start)]
results = {}
variants = {
    'actual': actual,
    'missing-yield': actual.replace('if (ready && yield_after_reply) KrnSwitch();',
                                    '(void)yield_after_reply;'),
    'locked-yield': actual.replace('big_unlock();',
                                   'if (ready && yield_after_reply) KrnSwitch(); big_unlock();'),
}
assert all(v != actual for k, v in variants.items() if k != 'actual')
for name, code in variants.items():
    target = out / name
    target.mkdir()
    (target / 'actual.inc').write_text(code)
    command = ['clang', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
               '-fsanitize=address,undefined', '-pthread', '-I' + str(target),
               str(here / 'test.c'), '-o', str(target / 'test')]
    subprocess.run(command, check=True)
    run = subprocess.run([str(target / 'test')], capture_output=True, text=True, timeout=10)
    (target / 'output.txt').write_text(run.stdout + run.stderr)
    results[name] = run.returncode
    assert (run.returncode == 0) == (name == 'actual'), name
    if name != 'actual':
        assert ('yields ==' if name == 'missing-yield' else '!locked') in run.stderr
(out / 'result.json').write_text(json.dumps({
    'state': 'HOST_PASS', 'source_sha256': hashlib.sha256(source.encode()).hexdigest(),
    'scope': 'served dispatch boundary; scheduler spy, not native scheduling',
    'returncodes': results}, indent=2) + '\n')
print('SERVED_YIELD HOST_PASS missing-yield and locked-yield controls rejected')
