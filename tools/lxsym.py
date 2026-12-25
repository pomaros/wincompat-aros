#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Runtime addresses of LinuxHost symbols for the debugger, from the
'[LX] run text main ADDR' line the controller prints at start.
usage: lxsym.py SYMBOL[+OFF]...   (prints hex addresses)
       lxsym.py --where ADDR...   (address -> symbol+offset)"""
import os, re, subprocess, sys
from pathlib import Path
BASE = str(Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2]))
ELF = BASE + '/Build/w-linux-host/LinuxHost'
serial = open(BASE + '/Build/w-linux-profile/runtime/serial.log', 'rb').read().decode('latin1')
m = re.findall(r'\[LX\] run text main (?:0x)?([0-9a-f]+)', serial)
if not m: sys.exit('no "[LX] run text main" line in serial.log yet')
runtime_main = int(m[-1], 16)
syms = {}
for line in subprocess.run([BASE + '/aros-crosstools/bin/llvm-nm', '-n', ELF], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 3 and p[1] in 'tT': syms[p[2]] = int(p[0], 16)
delta = runtime_main - syms['main']
if sys.argv[1:2] == ['--where']:
    ordered = sorted((a, n) for n, a in syms.items())
    for a in sys.argv[2:]:
        off = int(a, 16) - delta
        best = max((x for x in ordered if x[0] <= off), default=None)
        print(a, f'{best[1]}+{off - best[0]:x}' if best else '?')
else:
    for s in sys.argv[1:]:
        name, _, off = s.partition('+')
        print(f'{syms[name] + delta + (int(off, 16) if off else 0):x}')
