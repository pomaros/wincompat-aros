#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Print the kernel's scheduler trace of the lab VM: which task each CPU
took and gave up, when, and how it was queued.

sched-trace.py KERNEL [LAST]        (LAST entries, default 200)

KERNEL is the kernel.resource the VM booted (kernel-candidate.resource of a
build-restricted-domain-kernel.py output); core_SchedulerTrace must be in it
(aros-core arch/aarch64-native/kernel/kernel_scheduler.c). The ring is read
through QMP while the VM runs, so the newest entries may be a little torn.
Columns: microseconds since the first line shown, CPU, event, task. A
"gave up" line says what the task became (ready, wait) and why it is where
it is in the queue: "quantum over", "first" (kept its turn, preempted by a
higher priority) or nothing (at the end of its priority).
BNET_PROFILE selects the lab."""
import json, os, re, socket, struct, subprocess, sys, tempfile
from pathlib import Path

BASE = str(Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])) + '/'
PROFILE = Path(os.environ.get('BNET_PROFILE', BASE + 'Build/w-gdb-lab/profile'))
kernel = sys.argv[1]; last = int(sys.argv[2]) if len(sys.argv) > 2 else 200
nm = subprocess.run([BASE + 'aros-crosstools/bin/llvm-nm', '-n', kernel], capture_output=True, text=True).stdout
symbols = {f[2]: int(f[0], 16) for f in (l.split() for l in nm.splitlines()) if len(f) == 3}
serial = (PROFILE / 'runtime/serial.log').read_bytes().decode('latin1')
address, init = (int(x, 16) for x in re.findall(r'resident kernel.resource at 0x([0-9a-f]+) init 0x([0-9a-f]+)', serial)[-1])
base = address - symbols['Kernel_resident']
assert init - symbols['Kernel_Init'] == base, 'kernel load address not understood'
s = socket.socket(socket.AF_UNIX); s.connect(str(PROFILE / 'qmp.sock')); f = s.makefile('rw'); f.readline()
def cmd(**c):
    f.write(json.dumps(c) + '\n'); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return')
cmd(execute='qmp_capabilities')
def read(at, size):
    with tempfile.NamedTemporaryFile() as dump:
        cmd(execute='memsave', arguments={'val': at, 'size': size, 'filename': dump.name})
        return Path(dump.name).read_bytes()
# The data sections are loaded apart from the text, and the boot bundle keeps
# an unused copy of the kernel file: the ring is the copy that has entries.
assert 'core_SchedulerTrace' in symbols, 'this kernel has no scheduler trace'
ring = None
header = struct.pack('<II', 0x53434854, 1024)
for start in range(base - (64 << 20), base + (64 << 20), 4 << 20):
    try: image = read(start, (4 << 20) + 16)
    except Exception: continue
    at = image.find(header)
    while at >= 0 and at + 16 <= len(image):
        nxt, size = struct.unpack_from('<II', image, at + 8)
        if size == 24 and nxt:
            ring = start + at; break
        at = image.find(header, at + 4)
    if ring: break
assert ring is not None, 'scheduler trace not found near the kernel, or still empty'
magic, entries, nxt, size = struct.unpack('<IIII', read(ring, 16))
data = read(ring + 16, entries * size)
rows = []
for i in range(entries):
    us, task, cpu, event, state, flags, pri = struct.unpack_from('<QQBBBBb', data, i * size)
    if event: rows.append((us, cpu, event, task, state, flags, pri))
rows.sort()
rows = rows[-last:]
names = {}
def name(task):
    if task not in names:
        try:
            pointer, = struct.unpack('<Q', read(task + 16, 8))
            names[task] = read(pointer, 40).split(b'\0')[0].decode('latin1').strip() or f'{task:x}'
        except Exception as error:
            names[task] = f'{task:x}'
            print('name of', hex(task), 'not read:', error, file=sys.stderr)
    return names[task]
states = {1: 'added', 2: 'run', 3: 'ready', 4: 'wait', 5: 'except', 6: 'removed'}
start = rows[0][0] if rows else 0
for us, cpu, event, task, state, flags, pri in rows:
    what = 'runs   ' if event == 1 else 'gave up'
    how = '' if event == 1 else ' -> ' + states.get(state, str(state)) + (', quantum over' if flags & 1 else '') + (', first' if flags & 2 else '')
    print(f'{us - start:10d}  cpu{cpu}  {what}  {name(task)} ({pri}){how}')
