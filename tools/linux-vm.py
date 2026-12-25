#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Persistent QEMU profile for the Linux personality: update in place, never rebuild.

  prepare-kernel KERNEL [RAMPATH=FILE]...
                          replace kernel.resource in the image's boot bundle, and
                          optionally files of its RAM boot volume (e.g. Devs/virtio.device=...)
  sync DIR DEST           copy a host tree into the WORK volume (VM must be stopped)
  put FILE DEST           copy one file into the WORK volume (VM must be stopped)
  start                   boot the profile (HVF, 4096 MiB) in the background
  stop                    quit QEMU through QMP
  shot NAME               screenshot through QMP into the profile directory
  frame NAME              screenshot of the QEMU window itself, frame and title bar
                          included (needs the Cocoa display: LINUX_VM_DISPLAY=cocoa, the default)
  click X Y               left click at screen pixel X,Y (1024x768) through the USB tablet
"""
import json, os, runpy, shutil, socket, subprocess, sys, time
from pathlib import Path

BASE = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
PROFILE = BASE / 'Build/w-linux-profile'
IMAGE = PROFILE / 'runtime/System.img'
WORK = f'{IMAGE}@@67108864'
TEMPLATE = BASE / 'wincompat-aros/artifacts/w-bnet-setup-profile/command-setup.json'

def running():
    pid = PROFILE / 'qemu.pid'
    if not pid.exists():
        return None
    try:
        os.kill(int(pid.read_text()), 0)
        return int(pid.read_text())
    except (OSError, ValueError):
        return None

def need_stopped():
    if running():
        sys.exit('VM is running; stop it before writing the image')

def mtools(*args):
    subprocess.run(['/opt/homebrew/bin/' + args[0], *args[1:]], check=True, env={**os.environ, 'MTOOLS_SKIP_CHECK': '1'})

def encode(name):
    out = ''
    for i, ch in enumerate(name):
        trailing = i == len(name) - 1 and ch in '. ' and name not in ('.', '..')
        if ch in ':\\*?"<>|%' or ord(ch) < 32 or trailing:
            out += '%%%02X' % ord(ch)
        else:
            out += ch
    return out

def sync(src, dest):
    """Copy a tree; symbolic links become NAME.@sl files holding the target."""
    need_stopped()
    src = Path(src)
    made = set()
    def mkdir(d):
        parts = d.strip('/').split('/')
        for i in range(1, len(parts) + 1):
            p = '/'.join(parts[:i])
            if p in made:
                continue
            subprocess.run(['/opt/homebrew/bin/mmd', '-D', 'o', '-i', WORK, '::/' + p], capture_output=True)
            made.add(p)
    staging = PROFILE / 'sync-staging'
    if staging.exists():
        shutil.rmtree(staging)
    for root, dirs, files in os.walk(src):
        rel = Path(root).relative_to(src)
        target = Path(staging, *[encode(x) for x in rel.parts]) if rel.parts else staging
        target.mkdir(parents=True, exist_ok=True)
        for f in files + [d for d in dirs if Path(root, d).is_symlink()]:
            s = Path(root, f)
            if s.is_symlink():
                (target / (encode(f) + '.@sl')).write_text(os.readlink(s))
            else:
                os.link(s, target / encode(f)) if s.stat().st_dev == staging.stat().st_dev else shutil.copy2(s, target / encode(f))
    mkdir(dest)
    for entry in sorted(staging.iterdir()):
        subprocess.run(['/opt/homebrew/bin/mcopy', '-s', '-o', '-D', 'o', '-i', WORK, str(entry), '::/' + dest.strip('/') + '/'], check=True)
    shutil.rmtree(staging)

def prepare_kernel(kernel, ram_files=()):
    need_stopped()
    qpc = runpy.run_path(str(BASE / 'pomaros-native/tools/qemu-product-check'))
    parts = PROFILE / 'parts'
    shutil.rmtree(parts, ignore_errors=True)
    parts.mkdir()
    current = PROFILE / 'current.BND'
    mtools('mcopy', '-o', '-i', str(IMAGE), '::/AROS/GEN0.BND', str(current))
    out = PROFILE / 'linux.BND'
    components = {'kernel.resource': Path(kernel).resolve()}
    qpc['rebuild_bundle'](current, out, parts, '', components)
    if ram_files:
        # The first pass left the RAM volume in parts/SYS; patch a copy and rebuild.
        ram = PROFILE / 'ram-SYS.img'
        shutil.copyfile(parts / 'SYS', ram)
        for spec in ram_files:
            dest, src = spec.split('=', 1)
            mtools('mcopy', '-o', '-i', str(ram), str(Path(src).resolve()), '::/' + dest.strip('/'))
            print('RAM volume:', dest, '<-', src)
        components['SYS'] = ram
        qpc['rebuild_bundle'](current, out, parts, '', components)
    boot = PROFILE / 'linux-BOOT0.ID'
    boot.unlink(missing_ok=True)
    subprocess.run(['python3', str(BASE / 'pomaros-vm/tools/boot_generation.py'), 'create', '--bundle', str(out),
                    '--sequence', '1', '--slot', '0', '--state', 'accepted', '--output', str(boot)], check=True)
    mtools('mcopy', '-o', '-i', str(IMAGE), str(out), '::/AROS/GEN0.BND')
    mtools('mcopy', '-o', '-i', str(IMAGE), str(boot), '::/AROS/BOOT0.ID')
    print('kernel replaced in', IMAGE)

def start():
    if running():
        sys.exit('already running')
    cmd = json.loads(TEMPLATE.read_text())
    old = str(BASE / 'wincompat-aros/artifacts/w-bnet-setup-profile')
    cmd = [a.replace(old, str(PROFILE)) for a in cmd if a != '-S']
    cmd = [a.replace('tcp:127.0.0.1:60453', 'tcp:127.0.0.1:60463') for a in cmd]
    serial = PROFILE / 'runtime/serial.log'
    if serial.exists():
        serial.rename(PROFILE / f'runtime/serial-{int(time.time())}.log')
    cmd = [a.replace('serial-setup.log', 'serial.log') for a in cmd]
    # RAM ends at 4 GiB: guest addresses from 4 GiB up stay free of identity mappings
    cmd[cmd.index('-m') + 1] = os.environ.get('LINUX_VM_RAM', '4096')
    # SMP races in the AROS kernel (interrupt Signal, task contexts) stall I/O; one CPU until fixed
    cmd[cmd.index('-smp') + 1] = os.environ.get('LINUX_VM_CPUS', '2')
    # a visible QEMU window, so screenshots show the guest inside QEMU
    cmd[cmd.index('-display') + 1] = os.environ.get('LINUX_VM_DISPLAY', 'cocoa,show-cursor=on')
    (PROFILE / 'command.json').write_text(json.dumps(cmd, indent=1) + '\n')
    q = subprocess.Popen(cmd, stdout=open(PROFILE / 'qemu.log', 'wb'), stderr=subprocess.STDOUT, start_new_session=True)
    (PROFILE / 'qemu.pid').write_text(str(q.pid))
    print('qemu', q.pid)

def qmp(messages):
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(10)
        s.connect(str(PROFILE / 'qmp.sock'))
        f = s.makefile('rw')
        f.readline()
        out = []
        for m in [{'execute': 'qmp_capabilities'}, *messages]:
            f.write(json.dumps(m) + '\n'); f.flush()
            while True:
                r = json.loads(f.readline())
                if 'event' not in r:
                    break
            out.append(r)
        return out[1:]

def main():
    op = sys.argv[1]
    if op == 'prepare-kernel': prepare_kernel(sys.argv[2], sys.argv[3:])
    elif op == 'sync': sync(sys.argv[2], sys.argv[3])
    elif op == 'put':
        need_stopped(); mtools('mcopy', '-o', '-D', 'o', '-i', WORK, sys.argv[2], '::/' + sys.argv[3].strip('/'))
    elif op == 'start': start()
    elif op == 'stop':
        try: print(qmp([{'execute': 'quit'}]))
        except OSError as e: print('qmp:', e)
        for _ in range(50):
            if not running(): break
            time.sleep(0.2)
    elif op == 'shot':
        ppm = PROFILE / (sys.argv[2] + '.ppm')
        print(qmp([{'execute': 'screendump', 'arguments': {'filename': str(ppm)}}]))
        subprocess.run(['sips', '-s', 'format', 'png', str(ppm), '--out', str(ppm.with_suffix('.png'))], capture_output=True)
        print(ppm.with_suffix('.png'))
    elif op == 'frame':
        wid = subprocess.run(['swift', str(Path(__file__).with_name('qemu-window-id.swift'))],
                             capture_output=True, text=True).stdout.strip()
        if not wid: sys.exit('no QEMU window on screen (LINUX_VM_DISPLAY=none, or the M5 session is locked)')
        out = PROFILE / (sys.argv[2] + '.png')
        subprocess.run(['screencapture', '-x', '-l' + wid, str(out)], check=True)
        print(out)
    elif op == 'click':
        x, y = int(sys.argv[2]), int(sys.argv[3])
        pos = [{'type': 'abs', 'data': {'axis': 'x', 'value': x * 32767 // 1023}},
               {'type': 'abs', 'data': {'axis': 'y', 'value': y * 32767 // 767}}]
        btn = lambda down: {'type': 'btn', 'data': {'down': down, 'button': 'left'}}
        ev = lambda events: {'execute': 'input-send-event', 'arguments': {'events': events}}
        qmp([ev(pos)]); time.sleep(0.3)
        qmp([ev([btn(True)])]); time.sleep(0.15)
        qmp([ev([btn(False)])])
    else: sys.exit(__doc__)

if __name__ == '__main__':
    main()
