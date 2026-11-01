#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Replay the accepted Windows GUI scenario in a fresh supervised profile."""
import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--check', action='store_true', help='validate replay inputs without starting QEMU')
    args = parser.parse_args()
    out = args.out.resolve()
    if out.exists():
        parser.error('output must be a fresh directory')
    manifest = ROOT / 'artifacts/w-gui-coherent-preparation/combined-pair-command.json'
    command = json.loads(manifest.read_text())
    argv = command['argv'][:]
    argv[argv.index('--out') + 1] = str(out)
    for flag in ('--build', '--resources', '--source', '--wine-process', '--debugger-script'):
        path = Path(argv[argv.index(flag) + 1])
        if not path.is_absolute():
            path = ROOT / path
        if not path.exists():
            parser.error('missing retained input: ' + str(path))
    if args.check:
        print('Replay inputs present; no guest started.')
        return 0
    env = os.environ.copy()
    env.update(command['env'])
    return subprocess.run(argv, cwd=ROOT, env=env, check=False).returncode


if __name__ == '__main__':
    raise SystemExit(main())
