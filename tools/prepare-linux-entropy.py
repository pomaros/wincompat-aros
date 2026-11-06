#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Deliver a fresh, one-use LinuxHost seed through the running VM's agent."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control", required=True, help="WineDev control socket")
    args = parser.parse_args()
    destination = "VMWORK0:linux-entropy-" + uuid.uuid4().hex + ".seed"
    with tempfile.NamedTemporaryFile(prefix="linux-entropy-") as seed:
        seed.write(os.urandom(64))
        seed.flush()
        result = subprocess.run(
            [sys.executable, str(Path(__file__).with_name("wine-vm-control.py")),
             "--control", args.control, "put", seed.name, destination],
            capture_output=True, text=True, timeout=30,
        )
        if result.returncode:
            sys.exit("Entropy seed transfer failed; do not start the seeded workload")
        receipt = json.loads(result.stdout)
        if receipt.get("result") != "DELIVERED" or receipt.get("bytes") != 64:
            sys.exit("Entropy seed transfer was not confirmed")
    # No seed data, hashes or reusable host file are retained by this tool.
    print(destination)


if __name__ == "__main__":
    main()
