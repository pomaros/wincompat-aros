#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Install Build/<DIR>/kernel-candidate.resource into the older boot slot of the stopped lab image.

  install-lab-kernel.py DIR   DIR is a build-restricted-domain-kernel.py output under Build/

The bundle of the newest slot is rebuilt with that kernel and written to the other slot with the
next sequence; the newest slot stays as rollback. Receipts go to Build/<DIR>/install/.
--component replaces an existing module with --keep-kernel.
--stage2 replaces the stage-two payload the loader enters first.
--prepare-only builds and verifies the candidate without writing the image.
"""
import argparse, fcntl, hashlib, json, os, re, runpy, subprocess, sys, time
from pathlib import Path
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory')
parser.add_argument('--work-gib', type=int, help='update the boot ramdisk WORK mount to the image size')
parser.add_argument('--keep-kernel', action='store_true', help='retain the kernel while changing components or WORK geometry')
parser.add_argument('--component', action='append', default=[], metavar='NAME=FILE',
                    help='replace an existing non-kernel bundle component')
parser.add_argument('--sys-file', action='append', default=[], metavar='RELATIVE_PATH=FILE',
                    help='replace an existing file inside the SYS ramdisk')
parser.add_argument('--stage2', metavar='FILE',
                    help='replace the stage-two payload (build-stage2-delta.py), for a kernel whose boot contract changed')
parser.add_argument('--prepare-only', action='store_true', help='build the candidate without writing the image')
args = parser.parse_args()
if args.keep_kernel and args.work_gib is None and not args.component and not args.sys_file:
    parser.error('--keep-kernel requires a component or WORK change')
def replacements(values, allow_paths=False):
    result = {}
    for value in values:
        name, sep, path = value.partition('=')
        if not sep or not name or not path or name in result or any(ord(c)<32 for c in name):
            parser.error('invalid or duplicate replacement: '+value)
        if any(p in ('', '.', '..') for p in name.split('/')) or ':' in name or chr(92) in name:
            parser.error('invalid replacement name: '+name)
        if '/' in name and not allow_paths:
            parser.error('bundle component name must not contain a path')
        source = Path(path).resolve(strict=True)
        if not source.is_file(): parser.error('replacement must be a regular file')
        result[name] = source
    return result
components = replacements(args.component)
sys_files = replacements(args.sys_file, allow_paths=True)
base = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
profile = Path(os.environ.get('BNET_PROFILE', base / 'Build/w-gdb-lab/profile')).resolve()
out = base / 'Build' / args.directory
image = (profile / 'runtime/System.img').resolve()
kernel = out / 'kernel-candidate.resource'
lock = (profile / 'profile.lock').open('a+b')
try:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
except BlockingIOError:
    sys.exit('REFUSED: profile is locked by another run')
opened = subprocess.run(['/usr/sbin/lsof', '-t', str(image)], capture_output=True, text=True)
if opened.returncode != 1 or opened.stdout.strip():
    sys.exit('REFUSED: image is open')
if args.work_gib is not None and (not 32 <= args.work_gib <= 512 or
        image.stat().st_size != (64 << 20) + (args.work_gib << 30)):
    sys.exit('REFUSED: WORK geometry disagrees with the image size')
h = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
def mtool(name, *args):
    return subprocess.run(['/opt/homebrew/bin/' + name, '-i', str(image), *map(str, args)], env=env,
                          capture_output=True, text=True, check=True)
rec = out / 'install'
if rec.exists() and any(rec.iterdir()):
    sys.exit('REFUSED: install receipts already exist; use a fresh build directory')
rec.mkdir(exist_ok=True)
bg = runpy.run_path(str(base / 'pomaros-vm/tools/boot_generation.py'))['inspect_record']
(rec / 'directory-before.txt').write_text(mtool('mdir', '-b', '::/AROS').stdout)
for n in ['BOOT0.ID', 'GEN0.BND', 'BOOT1.ID', 'GEN1.BND']:
    mtool('mcopy', '-n', '::/AROS/' + n, rec / ('before-' + n))
slot = {i: bg((rec / f'before-BOOT{i}.ID').read_bytes(), expected_slot=i) for i in (0, 1)}
print('before', json.dumps(slot))
live = max(slot, key=lambda i: slot[i]['sequence']); target = 1 - live
assert h(rec / f'before-GEN{live}.BND') == slot[live]['bundle_sha256']
tool = base / 'pomaros-vm/tools/arosbundle'
source = rec / f'before-GEN{live}.BND'; data = source.read_bytes()
items = [json.loads(l) for l in subprocess.run([str(tool), 'inspect', str(source)], capture_output=True, text=True,
         check=True).stdout.splitlines() if l.startswith('{')]
for name in components:
    matches = [it for it in items if it['name'] == name]
    if len(matches) != 1 or matches[0]['type'] != 2:
        sys.exit('REFUSED: component is not one existing non-kernel module: '+name)
parts = out / 'parts'; parts.mkdir(exist_ok=True)
def create(output, replace):
    args = [str(tool), 'create', '--output', str(output)]
    for it in items:
        part = parts / it['name']
        part.write_bytes(replace[it['name']].read_bytes() if it['name'] in replace
                         else data[it['offset']:it['offset'] + it['size']])
        if it['type'] == 1:
            args += ['--kernel', str(part), '--kernel-name', it['name'], '--kernel-memory-size', str(it['memory_size'])]
        elif it['type'] == 3:
            args += ['--ramdisk', str(part), '--ramdisk-name', it['name']]
        else:
            args += ['--component', f"{it['name']}={part}"]
    subprocess.run(args, check=True, capture_output=True)
same = out / 'reproduced.BND'; create(same, {})
assert h(same) == h(source), 'bundle recipe does not reproduce the installed bundle'
same.unlink()
replace = {} if args.keep_kernel else {'kernel.resource': kernel}
replace.update(components)
if args.stage2:
    stage2 = [it for it in items if it['type'] == 1]
    assert len(stage2) == 1 and stage2[0]['name'] == 'aros-apple-stage2', 'unexpected stage-two item'
    replace['aros-apple-stage2'] = Path(args.stage2).resolve(strict=True)
if args.work_gib is not None or sys_files:
    item = next(it for it in items if it['type'] == 3 and it['name'] == 'SYS')
    ramdisk = out / 'ramdisk-grown.img'
    ramdisk.write_bytes(data[item['offset']:item['offset'] + item['size']])
    for index, (name, source) in enumerate(sys_files.items()):
        # A typo must not silently add an unused module to the ramdisk.
        previous = out / ('sys-before-' + str(index))
        subprocess.run(['/opt/homebrew/bin/mcopy', '-n', '-i', str(ramdisk),
                        '::/' + name, str(previous)], env=env, check=True)
        subprocess.run(['/opt/homebrew/bin/mcopy', '-o', '-i', str(ramdisk),
                        str(source), '::/' + name], env=env, check=True)
        readback = out / ('sys-readback-' + str(index))
        subprocess.run(['/opt/homebrew/bin/mcopy', '-n', '-i', str(ramdisk),
                        '::/' + name, str(readback)], env=env, check=True)
        assert h(readback) == h(source), 'SYS file readback differs'
    replace['SYS'] = ramdisk
if args.work_gib is not None:
    mount = subprocess.check_output(['/opt/homebrew/bin/mtype', '-i', str(ramdisk),
                                '::/Devs/WORK.mount'], env=env, text=True)
    if not re.search(r'^LowCyl\s*=\s*131072\s*$', mount, re.M):
        sys.exit('REFUSED: unexpected WORK offset in boot ramdisk')
    mount, count = re.subn(r'^HighCyl\s*=\s*\d+\s*$',
                      'HighCyl = '+str(131072 + (args.work_gib << 21) - 1), mount, flags=re.M)
    if count != 1:
        sys.exit('REFUSED: ambiguous WORK mount geometry')
    mountfile = out / 'WORK.mount'; mountfile.write_text(mount)
    subprocess.run(['/opt/homebrew/bin/mcopy', '-o', '-i', str(ramdisk), str(mountfile),
                '::/Devs/WORK.mount'], env=env, check=True)
    assert subprocess.check_output(['/opt/homebrew/bin/mtype', '-i', str(ramdisk),
                               '::/Devs/WORK.mount'], env=env) == mountfile.read_bytes()
    replace['SYS'] = ramdisk
bundle = out / 'candidate.BND'; create(bundle, replace)
record = out / f'BOOT{target}.ID'; record.unlink(missing_ok=True)
subprocess.run([sys.executable, str(base / 'pomaros-vm/tools/boot_generation.py'), 'create', '--bundle', str(bundle),
                '--sequence', str(slot[live]['sequence'] + 1), '--slot', str(target), '--state', slot[live]['state'],
                '--output', str(record)], check=True)
if args.prepare_only:
    result = {'state': 'PREPARED_IMAGE_UNCHANGED', 'bundle_sha256': h(bundle),
              'target_slot': target, 'rollback_slot': live,
              'record': bg(record.read_bytes(), expected_slot=target)}
    (rec / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))
    sys.exit(0)
for source, dest in [(bundle, f'GEN{target}.BND'), (record, f'BOOT{target}.ID')]:
    mtool('mcopy', '-o', source, '::/AROS/' + dest)
    copy = rec / ('readback-' + dest); mtool('mcopy', '-n', '::/AROS/' + dest, copy)
    assert h(copy) == h(source), 'readback differs'
for n in [f'BOOT{live}.ID', f'GEN{live}.BND']:
    copy = rec / ('unchanged-' + n); mtool('mcopy', '-n', '::/AROS/' + n, copy)
    assert h(copy) == h(rec / ('before-' + n)), 'rollback slot changed'
kernel_hash = next(it['sha256'] for it in items if it['name'] == 'kernel.resource') if args.keep_kernel else h(kernel)
result = {'state': 'INSTALLED_NOT_BOOT_QUALIFIED', 'time': time.time(), 'image': str(image), 'kernel_sha256': kernel_hash,
          'components': {name: {'source':str(path), 'sha256':h(path)} for name,path in components.items()},
          'sys_files': {name: {'source':str(path), 'sha256':h(path)} for name,path in sys_files.items()},
          'work_gib': args.work_gib, 'keep_kernel': args.keep_kernel,
          'bundle_sha256': h(bundle), 'rollback_slot': live, 'target_slot': target,
          'record': bg(record.read_bytes(), expected_slot=target), 'previous': slot}
(rec / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result['record']))
