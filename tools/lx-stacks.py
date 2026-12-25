#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Symbolize the blocked-call stacks of a LinuxHost report.

usage: lx-stacks.py HOST_LOG [PID...]

LinuxHost (with the frame words of musl patch 0007) prints, under each
"[LX]   blocked" line, "[LX]     stack pid P tid T: name+off ...". Images
loaded by the controller (the executable and ld-musl) are named by virtual
address; files mapped through mmap are named by file offset. This tool takes
the last report in the log, fetches each named file once from the guest
through tools/bnet-lab.py, converts offsets to addresses with the program
headers and prints function names with llvm-symbolizer."""
import os, re, subprocess, sys
from pathlib import Path

BASE = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
TOOLS = BASE / 'aros-crosstools/bin'
# Never reuse a different session's Wine build merely because its name matches.
CACHE = Path(os.environ.get('LX_STACK_CACHE', str(Path(sys.argv[1]).resolve().parent / 'guestbin')))
# Guest directories searched for a file name, in order.
DIRS = ['linux/lib', 'linux/usr/lib/wine/aarch64-unix', 'linux/usr/lib', 'linux/usr/bin', 'linux/usr/lib/wine']
LOADED = {'ld-musl-aarch64.so.1'}  # images elf.c loads: names carry addresses


def fetch(name):
    CACHE.mkdir(parents=True, exist_ok=True)
    local = CACHE / name
    if local.exists():
        return local if local.stat().st_size else None
    for d in DIRS:
        r = subprocess.run([sys.executable, str(BASE / 'wincompat-aros/tools/bnet-lab.py'), 'get',
                            f'VMWORK0:{d}/{name}', str(local)], capture_output=True, text=True)
        if r.returncode == 0 and local.exists() and local.stat().st_size:
            return local
    local.write_bytes(b'')
    return None


def loads(path):
    out = subprocess.run([str(TOOLS / 'llvm-readelf'), '-lW', str(path)], capture_output=True, text=True).stdout
    segs = []
    for line in out.splitlines():
        f = line.split()
        if f and f[0] == 'LOAD':
            segs.append((int(f[1], 16), int(f[2], 16), int(f[4], 16)))  # offset, vaddr, filesz
    return segs


def symbolize(path, addrs):
    if not addrs:
        return {}
    r = subprocess.run([str(TOOLS / 'llvm-symbolizer'), '--obj', str(path), '--functions=linkage', '--no-inlines',
                        '--relative-address'] + [hex(a) for a in addrs], capture_output=True, text=True).stdout
    blocks = [b.strip().splitlines() for b in r.strip().split('\n\n')]
    return {a: (b[0] if b else '?') for a, b in zip(addrs, blocks)}


def main():
    text = Path(sys.argv[1]).read_text(errors='replace').splitlines()
    pids = set(sys.argv[2:])
    last = max((i for i, l in enumerate(text) if '[LX] alive:' in l), default=-1)
    report = text[last:] if last >= 0 else text
    end = next((i for i, l in enumerate(report) if i and '[LX] alive:' in l), len(report))
    report = report[:end]
    blocked = {}
    stacks = []
    for line in report:
        m = re.search(r'blocked pid (\d+) tid (\d+) nr (\d+) \((.*)\)', line)
        if m:
            blocked[(m[1], m[2])] = (m[3], m[4])
        m = re.search(r'stack pid (\d+) tid (\d+): (.*)', line)
        if m and (not pids or m[1] in pids):
            stacks.append((m[1], m[2], m[3].split()))
    want = {}
    for _, _, frames in stacks:
        for fr in frames:
            if '+' in fr:
                name, off = fr.rsplit('+', 1)
                want.setdefault(name, set()).add(int(off, 16))
    names = {}
    for name, offs in want.items():
        path = fetch(name)
        if not path:
            continue
        segs = loads(path)
        conv = {}
        for o in offs:
            if name in LOADED:
                conv[o] = o
            else:
                conv[o] = next((o - so + sv for so, sv, sz in segs if so <= o < so + sz), o)
        syms = symbolize(path, sorted(set(conv.values())))
        for o in offs:
            names[(name, o)] = syms.get(conv[o], '?')
    for pid, tid, frames in stacks:
        nr, args = blocked.get((pid, tid), ('?', ''))
        print(f'pid {pid} tid {tid} nr {nr} ({args})')
        for fr in frames:
            if '+' in fr:
                name, off = fr.rsplit('+', 1)
                print(f'    {names.get((name, int(off, 16)), "?"):48s} {fr}')
            else:
                print(f'    {"?":48s} {fr}')


if __name__ == '__main__':
    main()
