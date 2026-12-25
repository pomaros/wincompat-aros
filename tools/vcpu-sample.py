#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sample every vCPU of the lab VM through QMP and say where the time goes.

usage: vcpu-sample.py KERNEL [SAMPLES [INTERVAL_MS [exact [CONTROLLER [HOST_LOG]]]]]   (default 200 samples, 25 ms apart;
       "exact" names kernel samples as function+offset, to read against a disassembly;
       CONTROLLER is the LinuxHost binary the session runs: its functions are named
       too, from the "[LX] run text main" line. Supply its HOST_LOG when
       another controller has launched since this session; otherwise use serial.)

KERNEL is the kernel.resource the VM booted (a build-restricted-domain-kernel.py
kernel-candidate.resource). Its load address is found from the idle loop: the EL1
address sampled most often that puts the kernel's only WFI on a 2 KiB boundary.

Each sample reads PC and PSTATE of every vCPU ("info registers -a"). A sample is
  idle     EL1 in the WFI loop
  idle_poll EL1 in the busy idle poll, separate from useful kernel work and WFI
  kernel   any other EL1 address, named by function
  native   EL0 in the code window or the resident modules (AROS programs: LinuxHost, system tasks)
  guest    EL0 below the code window (the Linux/Wine processes)
Prints the share of each class per CPU and the most frequent addresses of each class."""
import bisect, collections, json, os, re, socket, subprocess, sys, time
from pathlib import Path

BASE = str(Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])) + '/'
PROFILE = Path(os.environ.get('BNET_PROFILE', BASE + 'Build/w-gdb-lab/profile'))
SOCK = str(PROFILE / 'qmp.sock')
WINDOW = 0x400000000000
kernel = sys.argv[1]
n = int(sys.argv[2]) if len(sys.argv) > 2 else 200
gap = (int(sys.argv[3]) if len(sys.argv) > 3 else 25) / 1000
exact = len(sys.argv) > 4 and sys.argv[4] == 'exact'
lx, lx_starts, lx_deltas = [], [], []
serial = (PROFILE / 'runtime/serial.log').read_bytes().decode('latin1')
if len(sys.argv) > 5:
    out = subprocess.run([BASE + 'aros-crosstools/bin/llvm-nm', '-n', sys.argv[5]], capture_output=True, text=True).stdout
    lx = [(int(f[0], 16), f[2]) for f in (l.split() for l in out.splitlines()) if len(f) == 3 and f[1] in 'tT']
    lx_starts = [a for a, _ in lx]
    main = dict((n, a) for a, n in lx)['main']
    # A warm session can replace the binary without resetting serial.log.
    # Old load addresses belong to different binaries and cannot be symbolized
    # with this controller's symbol table. Use the latest launch only.
    source = Path(sys.argv[6]).read_text(errors='replace') if len(sys.argv) > 6 else serial
    launches = re.findall(r'\[LX\] run text main (?:0x)?([0-9a-f]+)', source)
    if len(sys.argv) > 6 and len(launches) != 1:
        sys.exit('HOST_LOG must identify exactly one controller launch')
    lx_deltas = [int(launches[-1], 16) - main] if launches else []
    if launches:
        print('controller main at', launches[-1], 'from', sys.argv[6] if len(sys.argv) > 6 else 'latest serial launch')
def lx_name(pc):
    for delta in lx_deltas:
        off = pc - delta
        if lx and lx_starts[0] <= off < lx_starts[-1] + 0x4000:
            return lx[bisect.bisect_right(lx_starts, off) - 1][1]
    return None
nm = subprocess.run([BASE + 'aros-crosstools/bin/llvm-nm', '-n', kernel], capture_output=True, text=True).stdout
syms = [(int(f[0], 16), f[2]) for f in (l.split() for l in nm.splitlines()) if len(f) == 3 and f[1] in 'tT']
starts = [a for a, _ in syms]
wfi = dict((name, a) for a, name in syms)['AROSAppleKernelIdleLoop']
s = socket.socket(socket.AF_UNIX); s.connect(SOCK); f = s.makefile('rw')
f.readline()
def cmd(**c):
    f.write(json.dumps(c) + '\n'); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r:
            return r.get('return')
cmd(execute='qmp_capabilities')
samples = collections.defaultdict(list)
for _ in range(n):
    text = cmd(execute='human-monitor-command', arguments={'command-line': 'info registers -a'})
    for block in re.split(r'\n(?=CPU#)', text):
        m = re.search(r'CPU#(\d+)', block); pc = re.search(r'PC=([0-9a-f]+)', block); el = re.search(r'EL(\d)[ht]', block)
        if m and pc and el:
            samples[int(m[1])].append((int(el[1]), int(pc[1], 16)))
    time.sleep(gap)
el1 = collections.Counter(pc for v in samples.values() for el, pc in v if el)
symbols = dict((name, a) for a, name in syms)
idle_poll = symbols.get('AROSAppleKernelIdlePoll')
idle_poll_end = next((a for a in starts if idle_poll is not None and a > idle_poll), idle_poll)
resident = re.findall(r'resident kernel.resource at 0x([0-9a-f]+) init 0x([0-9a-f]+)', serial)
base = None
if resident and 'Kernel_resident' in symbols and 'Kernel_Init' in symbols:
    address, init = (int(x, 16) for x in resident[-1])
    candidate = address - symbols['Kernel_resident']
    if init - symbols['Kernel_Init'] == candidate:
        base = candidate
if base is None:
    base = next((pc - wfi - d for pc, _ in el1.most_common() for d in (4, 0) if (pc - wfi - d) % 0x800 == 0), None)
def name(pc):
    if base is None or not base <= pc < base + starts[-1] + 0x10000:
        return f'{pc:x}'
    i = bisect.bisect_right(starts, pc - base) - 1
    return f'{syms[i][1]}+{pc - base - syms[i][0]:x}' if exact else syms[i][1]
print(f'kernel text at {base:x}' if base is not None else 'kernel text not located (no idle sample)')
for cpu in sorted(samples):
    cls = collections.Counter(); top = collections.defaultdict(collections.Counter)
    for el, pc in samples[cpu]:
        idle = base is not None and pc - base in (wfi, wfi + 4)
        polling = base is not None and idle_poll is not None and idle_poll <= pc - base < idle_poll_end
        rom = base is not None and base - 0x100000 <= pc < base + 0x1000000  # resident modules follow the kernel
        c = ('idle' if idle else 'idle_poll' if polling else 'kernel') if el else ('native' if pc >= WINDOW or rom else 'guest')
        cls[c] += 1
        top[c][name(pc) if c == 'kernel' or rom else lx_name(pc) or f'{pc >> 16 << 16:x}'] += 1
    total = len(samples[cpu])
    print(f'CPU{cpu}: ' + '  '.join(f'{c} {100 * cls[c] // total}%' for c in ('idle', 'idle_poll', 'kernel', 'native', 'guest')))
    for c in ('idle_poll', 'kernel', 'native', 'guest'):
        if cls[c]:
            print(f'   {c:9s} ' + ' '.join(f'{k}:{v}' for k, v in top[c].most_common(24 if exact else 8)))
