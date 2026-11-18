#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Verify that the Linux Venus ICD terminates when its renderer closes."""

import argparse
import os
from pathlib import Path
import resource
import signal
import socket
import struct
import subprocess
import tempfile

VTEST_CREATE_RENDERER = 8
TIMEOUT_SECONDS = 5


def read_frame(peer, size):
    frame = bytearray()
    while len(frame) < size:
        chunk = peer.recv(size - len(frame))
        if not chunk:
            raise RuntimeError(f"truncated vtest startup frame ({len(frame)}/{size} bytes)")
        frame.extend(chunk)
    return frame


def exercise(icd, command):
    with tempfile.TemporaryDirectory() as directory, socket.socket(socket.AF_UNIX) as listener:
        endpoint = Path(directory) / "vtest.sock"
        listener.bind(str(endpoint))
        listener.listen(1)
        listener.settimeout(TIMEOUT_SECONDS)
        environment = dict(os.environ, VN_DEBUG="vtest", VTEST_SOCKET_NAME=str(endpoint),
                           VK_DRIVER_FILES=str(icd))
        with subprocess.Popen(command, env=environment, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True) as client:
            try:
                peer, _ = listener.accept()
                with peer:
                    peer.settimeout(TIMEOUT_SECONDS)
                    length, opcode = struct.unpack("<II", read_frame(peer, 8))
                    if opcode != VTEST_CREATE_RENDERER or not 1 <= length <= 256:
                        raise RuntimeError(f"unexpected create renderer frame ({opcode=}, {length=})")
                    read_frame(peer, length)
                    # The pinned ICD sends PING_PROTOCOL_VERSION and RESOURCE_BUSY_WAIT
                    # before attempting to read the vtest negotiation response.
                    read_frame(peer, 24)
                    peer.shutdown(socket.SHUT_WR)
                    stdout, _ = client.communicate(timeout=TIMEOUT_SECONDS)
                if client.returncode != -signal.SIGABRT:
                    raise RuntimeError(f"client exit {client.returncode}: {stdout.strip()}")
            except subprocess.TimeoutExpired as exc:
                raise RuntimeError("Venus client kept running after renderer EOF") from exc
            finally:
                if client.poll() is None:
                    client.kill()
                    client.communicate()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("icd", type=Path, help="loader manifest for the pinned Linux Venus ICD")
    parser.add_argument("client", nargs=argparse.REMAINDER,
                        help="local Vulkan workload, such as vulkaninfo --summary")
    args = parser.parse_args()
    if not args.client or not args.icd.is_file():
        parser.error("provide an ICD manifest and a Vulkan client command")
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    try:
        exercise(args.icd.resolve(), args.client)
    except (OSError, RuntimeError) as exc:
        parser.exit(1, f"FAIL: {exc}\n")
    print("PASS: the Venus client terminated at renderer EOF")


if __name__ == "__main__":
    main()
