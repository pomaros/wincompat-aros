#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Package and supervise a source-bound kernel candidate's native boot regression."""
import argparse
import fcntl
import hashlib
import json
from pathlib import Path
import subprocess
import sys

BASE = Path(__file__).resolve().parents[2]


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--efi', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--smp', action='store_true', help='require the two-CPU native Exec proof')
    args = parser.parse_args()
    build, efi, out = args.build.resolve(), args.efi.resolve(), args.out.resolve()
    if out.exists():
        parser.error('use a fresh output directory')
    if (build/'DEVELOPMENT-DELTA.json').exists():
        parser.error('candidate must have a coherent SDK')
    metadata = json.loads((build/'vm-build-environment.json').read_text())
    configure = json.loads((build/'vm-configure-command.json').read_text())
    source = Path(configure[0]).parent
    if args.smp != ('--enable-target-variant=smp' in configure):
        parser.error('select --smp exactly for a configured SMP SDK')
    revision = subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip()
    if revision != metadata['source_revision']:
        parser.error('configured source revision changed')
    if subprocess.check_output(['git', '-C', str(source), 'status', '--porcelain']):
        parser.error('candidate source must be clean')
    vm = BASE/'pomaros-vm'
    packager, runner = vm/'tools/package-core.py', vm/'tools/run-qemu.py'
    firmware = Path('/opt/homebrew/share/qemu/edk2-aarch64-code.fd')
    inputs = [efi, packager, runner, firmware, Path(__file__).resolve(),
              build/'vm-build-environment.json', build/'vm-configure-command.json']
    hashes = {str(p): digest(p) for p in inputs}
    out.mkdir(parents=True)
    profile_lock = (out/'profile.lock').open('x')
    fcntl.flock(profile_lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    result = {'result': 'FAIL', 'scope': ('two-CPU native Exec regression; restricted SMP admission not exercised' if args.smp else 'actual AROS native boot regression; restricted task admission not exercised'),
              'source_commit': revision, 'build_metadata': metadata, 'input_hashes': hashes, 'commands': [],
              'profile_lock': str(out/'profile.lock'), 'isolated_profile': str(out/'runtime/esp')}
    try:
        # package-core selects the platform probe only for headless images;
        # the SMP desktop embeds the CLI probe and has separate native gates.
        commands = [
            [sys.executable, str(packager), '--backend', 'qemu', '--build', str(build),
             '--efi', str(efi), '--output', str(out/'esp'),
             *(['--profile','wanderer','--virtio-gpu','--usb-desktop','--smp-exec','--desktop-session','12'] if args.smp else [])],
            [sys.executable, str(runner), '--esp', str(out/'esp'), '--output', str(out/'runtime'),
             '--accel', 'tcg', '--profile', 'wanderer' if args.smp else 'core', '--supervise', '--timeout', '180' if args.smp else '90',
             *(['--cpus','2','--console','virtio','--virtio-desktop','--require-exec-smp','--require-gpu-irq','--msi-controller','gicv2m'] if args.smp else []),
             '--require-timer', '--require-irq-chain',
             *([] if args.smp else ['--require-platform']), '--firmware', str(firmware)],
        ]
        # The runtime runner owns the QEMU deadline, stopped-register failure
        # capture and process cleanup. Do not kill its supervisor prematurely.
        for name, command in zip(('package', 'runtime'), commands):
            with (out/(name+'.log')).open('w') as log:
                completed = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT)
            result['commands'].append({'name': name, 'argv': command, 'exit': completed.returncode})
            if completed.returncode:
                raise RuntimeError(name+' failed; see retained log and runtime diagnostics')
        result['package'] = json.loads((out/'esp/provenance.json').read_text())
        verdict = json.loads((out/'runtime/verdict.json').read_text())
        result['runtime'] = verdict
        if (verdict['result'] != 'PASS' or not verdict['supervisor_preflight'] or
                verdict['backend'] != 'tcg' or verdict['cpus'] != (2 if args.smp else 1) or
                not all(verdict[k] for k in ('timer_required', 'irq_chain_required')) or
                verdict['platform_required'] != (not args.smp)):
            raise RuntimeError('native regression qualification incomplete')
        if args.smp and not (verdict.get('exec_smp_verified') and verdict.get('widget_image_captured')):
            raise RuntimeError('SMP native execution evidence incomplete')
        if result['package']['source_revision'] != revision:
            raise RuntimeError('package source mismatch')
        if hashes != {str(p): digest(p) for p in inputs}:
            raise RuntimeError('inputs changed during qualification')
        if subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip() != revision:
            raise RuntimeError('source changed during qualification')
        if subprocess.check_output(['git', '-C', str(source), 'status', '--porcelain']):
            raise RuntimeError('source became dirty during qualification')
        result['result'] = 'PASS'
    except Exception as error:
        result['error'] = str(error)
    finally:
        fcntl.flock(profile_lock, fcntl.LOCK_UN)
        profile_lock.close()
    (out/'result.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps({k: result[k] for k in ('result', 'error') if k in result}))
    return int(result['result'] != 'PASS')


if __name__ == '__main__':
    raise SystemExit(main())
