#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Install Build/<DIR>/kernel-candidate.resource into the older boot slot of the stopped lab image.

  install-lab-kernel.py DIR   DIR is a build-restricted-domain-kernel.py output under Build/

The bundle of the newest slot is rebuilt with that kernel and written to the other slot with the
next sequence; the newest slot stays as rollback. Receipts go to Build/<DIR>/install/.
"""
import hashlib, json, os, runpy, subprocess, sys, time
from pathlib import Path
base = Path('/Users/jkn/Source/aros-project')
profile = base / 'Build/w-linux-launch'; out = base / 'Build' / sys.argv[1]
image = (profile / 'runtime/System.img').resolve()
kernel = out / 'kernel-candidate.resource'
try:
    os.kill(int((profile / 'qemu.pid').read_text()), 0)
    sys.exit('REFUSED: QEMU is live')
except (ProcessLookupError, ValueError):
    pass
opened = subprocess.run(['/usr/sbin/lsof', '-t', str(image)], capture_output=True, text=True)
if opened.returncode != 1 or opened.stdout.strip():
    sys.exit('REFUSED: image is open')
h = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
def mtool(name, *args):
    return subprocess.run(['/opt/homebrew/bin/' + name, '-i', str(image), *map(str, args)], env=env,
                          capture_output=True, text=True, check=True)
rec = out / 'install'; rec.mkdir(exist_ok=True)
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
bundle = out / 'candidate.BND'; create(bundle, {'kernel.resource': kernel})
record = out / f'BOOT{target}.ID'; record.unlink(missing_ok=True)
subprocess.run([sys.executable, str(base / 'pomaros-vm/tools/boot_generation.py'), 'create', '--bundle', str(bundle),
                '--sequence', str(slot[live]['sequence'] + 1), '--slot', str(target), '--state', slot[live]['state'],
                '--output', str(record)], check=True)
for source, dest in [(bundle, f'GEN{target}.BND'), (record, f'BOOT{target}.ID')]:
    mtool('mcopy', '-o', source, '::/AROS/' + dest)
    copy = rec / ('readback-' + dest); mtool('mcopy', '-n', '::/AROS/' + dest, copy)
    assert h(copy) == h(source), 'readback differs'
for n in [f'BOOT{live}.ID', f'GEN{live}.BND']:
    copy = rec / ('unchanged-' + n); mtool('mcopy', '-n', '::/AROS/' + n, copy)
    assert h(copy) == h(rec / ('before-' + n)), 'rollback slot changed'
result = {'state': 'INSTALLED_NOT_BOOT_QUALIFIED', 'time': time.time(), 'image': str(image), 'kernel_sha256': h(kernel),
          'bundle_sha256': h(bundle), 'rollback_slot': live, 'target_slot': target,
          'record': bg(record.read_bytes(), expected_slot=target), 'previous': slot}
(rec / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result['record']))
