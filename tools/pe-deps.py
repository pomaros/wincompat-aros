#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Resolve a Windows executable's DLL imports recursively, as Wine would find them.

usage: pe-deps.py FILE.exe|.dll [--dir EXTRA_DIR]... [--wine ROOT] [--all]

Searches, in order: the program's own directory, the extra directories, then
Wine's builtin directory for the file's architecture under ROOT
(default: the guest Linux root staged on the host). Prints the tree of
missing DLLs with who needs them; --all prints every resolved DLL too.
Pass --api-set-schema with the actual native Wine apisetschema.dll to resolve
API-set contracts through their v6 namespace and importer aliases. Without it,
contracts absent as files are reported missing. This checks module imports, not
individual exports or all of Wine's runtime search/override rules. A missing
delay-load DLL only fails when the program actually calls into it.
"""
import os, argparse, re, struct, subprocess, sys
from pathlib import Path
PROJECT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])

READOBJ = str(PROJECT/'aros-crosstools/bin/llvm-readobj')
ARCH_DIR = {'IMAGE_FILE_MACHINE_I386': 'i386-windows', 'IMAGE_FILE_MACHINE_ARM64': 'aarch64-windows',
            'IMAGE_FILE_MACHINE_AMD64': 'x86_64-windows', 'IMAGE_FILE_MACHINE_ARM64X': 'aarch64-windows',
            'IMAGE_FILE_MACHINE_ARM64EC': 'aarch64-windows'}

def inspect(path):
    result = subprocess.run([READOBJ, '--file-headers', '--coff-imports', str(path)],
                            capture_output=True, text=True)
    if result.returncode:
        raise ValueError(f"cannot inspect {path}: {result.stderr.strip()}")
    out = result.stdout
    machine = re.search(r'Machine: (\w+)', out)
    if not machine:
        raise ValueError(f"missing PE machine header in {path}")
    imports, delayed, current = [], [], None
    for line in out.splitlines():
        line = line.strip()
        if line.startswith('Import {'): current = imports
        elif line.startswith('DelayImport {'): current = delayed
        elif line.startswith('Name:') and current is not None:
            current.append(line.split(':', 1)[1].strip()); current = None
    return (machine.group(1) if machine else None), imports, delayed

def api_sets(path):
    """Read the actual Wine API-set v6 namespace, including importer aliases."""
    data = path.read_bytes()
    def unpack(fmt, offset, blob=data):
        size = struct.calcsize(fmt)
        if offset < 0 or offset + size > len(blob):
            raise ValueError("truncated API-set schema")
        return struct.unpack_from(fmt, blob, offset)
    pe, = unpack('<I', 60)
    if data[pe:pe+4] != b'PE\0\0':
        raise ValueError("invalid API-set PE signature")
    count, = unpack('<H', pe+6)
    optional, = unpack('<H', pe+20)
    namespace = None
    for i in range(count):
        at = pe+24+optional+i*40
        if data[at:at+8].rstrip(b'\0') != b'.apiset':
            continue
        size, offset = unpack('<II', at+16)
        if offset+size > len(data):
            raise ValueError("truncated API-set section")
        namespace = data[offset:offset+size]
        break
    if namespace is None:
        raise ValueError("missing .apiset section")
    version, size, flags, count, entries, hashes, factor = unpack('<7I', 0, namespace)
    if version != 6 or size > len(namespace) or size < 28:
        raise ValueError("unsupported API-set namespace (requires version6)")
    namespace = namespace[:size]
    def string(offset, length):
        if length % 2 or offset+length > len(namespace):
            raise ValueError("invalid API-set string")
        return namespace[offset:offset+length].decode('utf-16le').lower()
    mapping = {}
    for i in range(count):
        flags, no, nl, hashed, vo, vc = unpack('<6I', entries+i*24, namespace)
        values = []
        for j in range(vc):
            flags, ao, al, to, tl = unpack('<5I', vo+j*20, namespace)
            values.append((string(ao, al).removesuffix('.dll'), string(to, tl)))
        mapping[string(no, nl)+'.dll'] = values
    return mapping


def api_target(mapping, contract, importer):
    values = mapping.get(contract, ())
    parent = importer.lower().removesuffix('.dll')
    for alias, target in values:
        if alias == parent:
            return target
    return next((target for alias, target in values if not alias), None)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('file', type=Path)
    p.add_argument('--dir', action='append', type=Path, default=[])
    p.add_argument('--wine', type=Path, default=(PROJECT/'Build/w-linux-rootfs/usr/lib/wine'))
    p.add_argument('--all', action='store_true')
    p.add_argument('--api-set-schema', type=Path, help='actual native Wine apisetschema.dll (version6)')
    a = p.parse_args()
    try:
        contracts = api_sets(a.api_set_schema) if a.api_set_schema else {}
        machine, _, _ = inspect(a.file)
    except (OSError, ValueError, struct.error, UnicodeDecodeError) as exc:
        p.error(str(exc))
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
    inspected = set()
    while queue:
        path, parent = queue.pop()
        if path in inspected:
            continue
        inspected.add(path)
        try:
            _, imports, delayed = inspect(path)
        except ValueError as exc:
            p.error(str(exc))
        for name, sink, follow in [(n, missing, True) for n in imports] + [(n, delayed_missing, False) for n in delayed]:
            key = name.lower()
            target = api_target(contracts, key, path.name)
            found = index.get(target) if key in contracts and target else None if key in contracts else index.get(key)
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
