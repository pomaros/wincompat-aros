#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Stage the Linux AArch64 musl Venus driver, loader and shared libraries."""

import argparse
import hashlib
import json
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile

DRIVER = "libvulkan_virtio_aros.so"
LOADER = "libvulkan.so.1"
GUEST_LIBC = "libc.musl-aarch64.so.1"
GUEST_INTERPRETER = "ld-musl-aarch64.so.1"


def find_libraries(driver, loader):
    libraries = {DRIVER: driver, LOADER: loader}
    for entry in (driver, loader):
        dependencies = subprocess.run(["ldd", str(entry)], text=True, capture_output=True,
                                      timeout=15, check=True).stdout
        mappings = dict(re.findall(r"^\s*([\w.+-]+) => (/.+?) \(0x[\da-f]+\)\s*$",
                                   dependencies, flags=re.MULTILINE))
        if GUEST_LIBC not in mappings:
            raise ValueError(f"{entry} does not use the supported AArch64 musl runtime")
        for name, location in mappings.items():
            if name in (GUEST_LIBC, GUEST_INTERPRETER):
                continue
            library = Path(location).resolve(strict=True)
            if not library.is_file():
                raise ValueError(f"{name} does not resolve to a regular file")
            if libraries.setdefault(name, library) != library:
                raise ValueError(f"inconsistent dependency resolution for {name}")
    for library in libraries.values():
        dynamic = subprocess.run(["readelf", "-d", str(library)], text=True,
                                 capture_output=True, timeout=15, check=True).stdout
        needed = set(re.findall(r"\(NEEDED\).*Shared library: \[([^]]+)\]", dynamic))
        missing = needed.difference(libraries, (GUEST_LIBC, GUEST_INTERPRETER))
        if missing:
            raise ValueError(f"{library.name} has unstaged dependencies: {', '.join(sorted(missing))}")
    return libraries


def stage(driver, loader, output):
    if output.exists() or output.is_symlink():
        raise ValueError("the output directory must be new")
    libraries = find_libraries(driver, loader)
    with tempfile.TemporaryDirectory(prefix=".venus-", dir=output.parent) as work:
        tree = Path(work) / "runtime"
        (tree / "lib").mkdir(parents=True)
        files = {}
        for name, source in sorted(libraries.items()):
            relative = "lib/" + name
            destination = tree / relative
            shutil.copyfile(source, destination)
            with destination.open("rb") as stream:
                files[relative] = hashlib.file_digest(stream, "sha256").hexdigest()
        manifest = {"file_format_version": "1.0.1", "ICD": {
            "library_path": "./lib/" + DRIVER, "api_version": "1.4.354", "library_arch": "64"}}
        (tree / "window-icd.json").write_text(json.dumps(manifest, indent=2) + "\n")
        files["window-icd.json"] = hashlib.sha256((tree / "window-icd.json").read_bytes()).hexdigest()
        (tree / "SHA256SUMS").write_text("".join(f"{digest}  {name}\n" for name, digest in files.items()))
        tree.rename(output)
    print(f"Staged {len(libraries)} libraries in {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("driver", type=Path, help="the freshly built Venus ICD")
    parser.add_argument("loader", type=Path, help="the matching libvulkan.so.1")
    parser.add_argument("output", type=Path, help="new runtime directory")
    args = parser.parse_args()
    if (platform.system(), platform.machine()) != ("Linux", "aarch64"):
        parser.error("an AArch64 Linux musl builder is required")
    try:
        stage(args.driver.resolve(strict=True), args.loader.resolve(strict=True), args.output.absolute())
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        parser.exit(1, f"FAIL: {exc}\n")


if __name__ == "__main__":
    main()
