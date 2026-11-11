#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Read bounded per-CPU IPI counter deltas through the independent QMP debugger.

Requires the matching installed diagnostic kernel receipt and its boot marker.
Counters classify notifications, not CPU time; class counts may overlap.
"""
import argparse, hashlib, importlib.util, json, re, time
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--kernel-build', type=Path, required=True)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--seconds', type=float, default=10)
a = p.parse_args()
if not 1 <= a.seconds <= 60:
    p.error('measurement must last 1 to 60 seconds')
spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
state = lab.state()
serial = (lab.PROFILE / 'runtime/serial.log').read_text(errors='replace')
markers = re.findall(r'IPI counters version=1 at (?:0x)?([0-9a-fA-F]+) cpus=(\d+) stride=(\d+)', serial)
if not markers:
    p.error('running kernel has no IPI counter marker; no measurement made')
address, cpus, stride = markers[-1]
address, cpus, stride = int(address, 16), int(cpus), int(stride)
if not address or cpus != 32 or stride != 64:
    p.error('unsupported counter layout')
receipt = json.loads((a.kernel_build / 'install/result.json').read_text())
sha = hashlib.sha256((a.kernel_build / 'kernel-candidate.resource').read_bytes()).hexdigest()
generations = re.findall(r'generation selected; sequence=0x([0-9a-f]+) slot=0x([0-9a-f]+)', serial)
if not generations or tuple(int(v, 16) for v in generations[-1]) != (receipt['record']['sequence'], receipt['target_slot']) or sha != receipt['kernel_sha256']:
    p.error('installed receipt does not match selected boot generation/kernel')
if not lab.alive('qemu.pid'):
    p.error('profile VM is not running')
a.out.mkdir(parents=True, exist_ok=False)
fields = ['sent', 'memory', 'timer', 'other', 'zero', 'already_pending', 'received', 'empty']

def sample():
    before = time.monotonic()
    replies = lab.qmp({'execute': 'human-monitor-command', 'arguments': {
        'command-line': f'xp /{cpus * 8}gx 0x{address:x}'}})
    text = next(r['return'] for r in replies if isinstance(r.get('return'), str))
    words = []
    expected = address
    for line in text.splitlines():
        line_address, values = line.split(':', 1)
        if int(line_address, 16) != expected:
            raise RuntimeError('noncontiguous debugger response')
        row = [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]+)', values)]
        words.extend(row)
        expected += 8 * len(row)
    if len(words) != cpus * 8:
        raise RuntimeError('incomplete debugger response')
    return {'started': before, 'finished': time.monotonic(), 'raw': text,
            'cpus': [dict(zip(fields, words[i * 8:(i + 1) * 8])) for i in range(cpus)]}

first = sample()
(a.out / 'first.json').write_text(json.dumps(first, indent=2) + '\n')
time.sleep(a.seconds)
if lab.state().get('qemu') != state.get('qemu') or not lab.alive('qemu.pid'):
    raise SystemExit('VM changed during measurement')
last = sample()
(a.out / 'last.json').write_text(json.dumps(last, indent=2) + '\n')
deltas = [{key: last['cpus'][i][key] - first['cpus'][i][key] for key in fields} for i in range(cpus)]
if any(v < 0 for row in deltas for v in row.values()):
    raise SystemExit('counter reset or wrap during measurement')
result = {'result': 'COUNTER_DELTAS_CAPTURED', 'kernel_sha256': sha,
          'boot_sequence': receipt['record']['sequence'], 'qemu': state['qemu'],
          'session': state.get('session'), 'seconds': last['started'] - first['started'],
          'limitations': 'Snapshots are not atomic across CPUs/fields. Categories overlap; no latency or lost-interrupt verdict.',
          'cpus': {str(i): row for i, row in enumerate(deltas) if any(row.values())}}
(a.out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
