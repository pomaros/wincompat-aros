#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Copy a stopped lab's FAT32 WORK volume into a larger, new sparse image.

The source is retained. The profile lock and lsof check protect it throughout
the copy. This prepares an image; it never replaces the profile's System.img.
After switching to the copy while stopped, update its boot ramdisk mount with
install-lab-kernel.py DIRECTORY --work-gib N --keep-kernel before booting it.
"""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

BOOT_BYTES = 64 * 1024 * 1024


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--gib', type=int, required=True)
    args = parser.parse_args()
    profile, output = args.profile.resolve(), args.output.resolve()
    source = profile / 'runtime/System.img'
    if not 32 <= args.gib <= 512:
        parser.error('WORK size must be 32 to 512 GiB')
    if output.exists() or not output.parent.is_dir():
        parser.error('output must be a new file in an existing directory')
    with (profile / 'profile.lock').open('a+b') as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            parser.exit(1, 'REFUSED: profile is locked by another run\n')
        opened = subprocess.run(['/usr/sbin/lsof', '-t', str(source)], capture_output=True, text=True)
        if opened.returncode != 1 or opened.stdout:
            raise RuntimeError('source image is open, or lsof failed')
        with source.open('rb') as stream:
            boot = stream.read(BOOT_BYTES)
            bpb = stream.read(512)
        if len(boot) != BOOT_BYTES or bpb[510:512] != b'\x55\xaa':
            raise RuntimeError('missing boot prefix or WORK boot sector')
        if struct.unpack_from('<H', bpb, 11)[0] != 512 or bpb[82:90] != b'FAT32   ':
            raise RuntimeError('expected a FAT32 WORK volume with 512-byte sectors')
        before = source.stat()
        size = args.gib * 1024**3
        if size <= before.st_size - BOOT_BYTES:
            raise RuntimeError('new WORK volume must be larger than the old one')
        with output.open('xb') as stream:
            stream.write(boot)
            stream.truncate(BOOT_BYTES + size)
        env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
        def run(*command):
            return subprocess.check_output(command, env=env, text=True, stderr=subprocess.PIPE)
        run('/opt/homebrew/bin/mformat', '-i', str(output)+'@@'+str(BOOT_BYTES),
            '-T', str(size//512), '-F', '-c', '64', '-N', hex(struct.unpack_from('<I', bpb, 67)[0]), '::')
        with tempfile.TemporaryDirectory(prefix='lab-grow-') as temporary:
            config = Path(temporary) / 'mtools.conf'
            # mtools filenames use quoted C-style strings.
            config.write_text(''.join(f'drive {drive}: file={json.dumps(str(path))} offset={BOOT_BYTES}\n'
                                      for drive, path in [('s', source), ('t', output)]))
            env['MTOOLSRC'] = str(config)
            listing = run('/opt/homebrew/bin/mdir', '-/', '-b', 's:/')
            run('/opt/homebrew/bin/mcopy', '-s', '-p', '-m', 's:/*', 't:/')
            copied = run('/opt/homebrew/bin/mdir', '-/', '-b', 't:/')
            if sorted(line[2:] for line in listing.splitlines()) != sorted(line[2:] for line in copied.splitlines()):
                raise RuntimeError('copied path inventory differs')
            verified = {}
            for line in listing.splitlines():
                path = line[2:]
                if path.lower().endswith(('.reg', '.config', '.db')):
                    def digest(drive):
                        with subprocess.Popen(['/opt/homebrew/bin/mtype', drive+':'+path],
                                              env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
                            value = hashlib.file_digest(process.stdout, 'sha256').hexdigest()
                            process.stderr.read()
                            if process.wait():
                                raise RuntimeError('configuration readback failed: '+path)
                            return value
                    original = digest('s')
                    if digest('t') != original:
                        raise RuntimeError('configuration bytes differ: '+path)
                    verified[path] = original
        after = source.stat()
        if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
            raise RuntimeError('source changed during copy')
        with output.open('rb') as stream:
            if stream.read(BOOT_BYTES) != boot:
                raise RuntimeError('boot prefix changed')
        receipt = {'state': 'COPIED_NOT_BOOT_QUALIFIED', 'source': str(source),
                   'source_bytes': before.st_size, 'source_mtime_ns': before.st_mtime_ns,
                   'output': str(output), 'work_bytes': size,
                   'boot_sha256': hashlib.sha256(boot).hexdigest(),
                   'path_count': len(listing.splitlines()), 'verified_configuration': verified}
        Path(str(output)+'.json').write_text(json.dumps(receipt, indent=2)+'\n')
        print(json.dumps({key: value for key, value in receipt.items() if key != 'verified_configuration'}))


if __name__ == '__main__':
    main()
