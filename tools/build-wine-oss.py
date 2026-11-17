#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Rebuild the OSS backend with the exact cross configuration of an existing Wine build."""
import argparse
from pathlib import Path
import shlex
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", required=True, type=Path, help="matching configured Wine source tree")
    parser.add_argument("--reference", required=True, type=Path, help="existing Wine build with config.status")
    parser.add_argument("--include", required=True, type=Path, help="OSS4 include root with sys/soundcard.h")
    parser.add_argument("--out", required=True, type=Path, help="new build directory")
    parser.add_argument("--make", default="gmake")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    header = args.include.resolve() / "sys/soundcard.h"
    if not header.is_file() or not all(key in header.read_text() for key in ("SNDCTL_SYSINFO", "SNDCTL_ENGINEINFO")):
        parser.error("OSS4 development headers required")
    settings = subprocess.check_output(["sh", args.reference.resolve() / "config.status", "--config"], text=True)
    options = [arg for arg in shlex.split(settings) if arg not in ("--with-oss", "--without-oss")]
    flags = next((arg for arg in options if arg.startswith("CPPFLAGS=")), "CPPFLAGS=")
    options = [arg for arg in options if not arg.startswith("CPPFLAGS=")]
    options.extend(["--with-oss", "CPPFLAGS=-I" + shlex.quote(str(args.include.resolve())) + " " + flags[9:]])
    args.out.mkdir(parents=True, exist_ok=False)
    subprocess.run([args.source.resolve() / "configure", *options], cwd=args.out, check=True)
    targets = ["wineoss.so", "aarch64-windows/wineoss.drv", "i386-windows/wineoss.drv"]
    subprocess.run([args.make, "-j", str(args.jobs), *["dlls/wineoss.drv/" + t for t in targets]],
                   cwd=args.out, check=True)


if __name__ == "__main__":
    main()
