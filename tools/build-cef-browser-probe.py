#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the PE32 CEF consumer from pinned external headers; no runtime claim."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

CEF_COMMIT = "a98cd4cdc0fdc49b6c38ba10cec800922745441e"
ERROR_HEADER_SHA = "bcf802292c5df239891928aed23e495c5f1e25810b3fce7c02f23dfb42c9ddeb"
p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--cef-headers", type=Path, required=True)
p.add_argument("--chromium-headers", type=Path, required=True)
p.add_argument("--cc", type=Path, required=True)
p.add_argument("--out", type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[1]
cef = a.cef_headers.resolve()
chromium = a.chromium_headers.resolve()
commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=cef, text=True).strip()
if commit != CEF_COMMIT:
    p.error("CEF headers must be pinned to " + CEF_COMMIT)
if subprocess.check_output(["git", "status", "--porcelain", "--", "include"], cwd=cef):
    p.error("CEF include tree must be clean")
error_header = chromium / "net/base/net_error_list.h"
digest = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
if digest(error_header) != ERROR_HEADER_SHA:
    p.error("Chromium 108.0.5359.125 error header hash mismatch")
out = a.out.resolve()
out.mkdir(parents=True, exist_ok=True)
source = root / "tests/linux/cef-browser.c"
exe = out / "cef-browser.exe"
command = [str(a.cc.absolute()), "-std=gnu11", "-Wall", "-Wextra", "-Werror",
           "-O2", "-static", "-municode", "-I" + str(cef), "-I" + str(chromium),
           str(source), "-o", str(exe)]
subprocess.run(command, check=True)
receipt = dict(kind="compile-only", cef_commit=commit,
               chromium_commit="5b477e094962242f87536cc5089044bd37c0f052",
               error_header_sha256=digest(error_header), source_sha256=digest(source),
               html_sha256=digest(root / "tests/linux/cef-browser.html"),
               exe_sha256=digest(exe), command=command)
(out / "cef-browser-build.json").write_text(json.dumps(receipt, indent=2) + "\n")
print(json.dumps(dict(result="COMPILED", exe=str(exe), sha256=digest(exe))))
