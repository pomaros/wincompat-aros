#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Resolve a Windows executable's DLL imports recursively, as Wine would find them.

usage: pe-deps.py FILE.exe|.dll [--dir EXTRA_DIR]... [--wine ROOT] [--all]

Searches, in order: the program's own directory, the extra directories, then
Wine's builtin directory for the file's architecture under ROOT
(default: the guest Linux root staged on the host). Prints the tree of
missing DLLs with who needs them; --all prints every resolved DLL too.
Imports by ordinal and delay-load imports are listed separately: a missing
delay-load DLL only fails when the program actually calls into it.
"""
import argparse, re, subprocess, sys
from pathlib import Path

READOBJ = '/Users/jkn/Source/aros-project/aros-crosstools/bin/llvm-readobj'
ARCH_DIR = {'IMAGE_FILE_MACHINE_I386': 'i386-windows', 'IMAGE_FILE_MACHINE_ARM64': 'aarch64-windows',
            'IMAGE_FILE_MACHINE_AMD64': 'x86_64-windows', 'IMAGE_FILE_MACHINE_ARM64X': 'aarch64-windows',
            'IMAGE_FILE_MACHINE_ARM64EC': 'aarch64-windows'}

def inspect(path):
    out = subprocess.run([READOBJ, '--file-headers', '--coff-imports', str(path)],
                         capture_output=True, text=True).stdout
    machine = re.search(r'Machine: (\w+)', out)
    imports, delayed, current = [], [], None
    for line in out.splitlines():
        line = line.strip()
        if line.startswith('Import {'): current = imports
        elif line.startswith('DelayImport {'): current = delayed
        elif line.startswith('Name:') and current is not None:
            current.append(line.split(':', 1)[1].strip()); current = None
    return (machine.group(1) if machine else None), imports, delayed

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('file', type=Path)
    p.add_argument('--dir', action='append', type=Path, default=[])
    p.add_argument('--wine', type=Path, default=Path('/Users/jkn/Source/aros-project/Build/w-linux-rootfs/usr/lib/wine'))
    p.add_argument('--all', action='store_true')
    a = p.parse_args()
    machine, _, _ = inspect(a.file)
    arch = ARCH_DIR.get(machine)
    print(f'{a.file.name}: {machine} -> {arch}')
    dirs = [a.file.parent, *a.dir] + ([a.wine / arch] if arch else [])
    index = {}
    for d in dirs:
        if d.is_dir():
            for f in d.iterdir():
                index.setdefault(f.name.lower(), f)
    seen, missing, delayed_missing = {}, {}, {}
    queue = [(a.file, None)]
    while queue:
        path, parent = queue.pop()
        _, imports, delayed = inspect(path)
        for name, sink, follow in [(n, missing, True) for n in imports] + [(n, delayed_missing, False) for n in delayed]:
            key = name.lower()
            found = index.get(key)
            if not found:
                sink.setdefault(key, set()).add(path.name)
                continue
            if key not in seen:
                seen[key] = found
                if follow: queue.append((found, path.name))
    if a.all:
        for k in sorted(seen): print(f'  ok      {k:40} {seen[k]}')
    for k in sorted(missing): print(f'  MISSING {k:40} needed by {", ".join(sorted(missing[k]))}')
    for k in sorted(delayed_missing): print(f'  delay   {k:40} delay-loaded by {", ".join(sorted(delayed_missing[k]))}')
    print(f'{len(seen)} resolved, {len(missing)} missing, {len(delayed_missing)} delay-load missing')
    return 1 if missing else 0

if __name__ == '__main__':
    sys.exit(main())
