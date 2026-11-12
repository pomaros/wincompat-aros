#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Write one debugger-verified byte sequence to a running QEMU guest.

usage: rsp-memory-write.py PORT ADDRESS EXPECTED_HEX REPLACEMENT_HEX

The guest is stopped only for the compare/write/readback transaction and is
always resumed before the tool exits.  A stale or unexpected value is refused.
"""
import socket
import sys


if len(sys.argv) != 5:
    raise SystemExit(__doc__)

port = int(sys.argv[1])
address = int(sys.argv[2], 0)
expected = bytes.fromhex(sys.argv[3])
replacement = bytes.fromhex(sys.argv[4])
if not expected or len(expected) != len(replacement):
    raise SystemExit("expected and replacement must have the same nonzero length")

s = socket.create_connection(("127.0.0.1", port), timeout=20)
buffer = b""


def send(payload):
    raw = payload.encode()
    s.sendall(b"$%s#%02x" % (raw, sum(raw) & 255))


def receive():
    global buffer
    while True:
        if b"$" in buffer:
            start = buffer.index(b"$")
            if b"#" in buffer[start:]:
                end = buffer.index(b"#", start)
                if len(buffer) >= end + 3:
                    body = buffer[start + 1:end].decode()
                    buffer = buffer[end + 3:]
                    s.sendall(b"+")
                    return body
        buffer += s.recv(65536)


def command(payload):
    send(payload)
    while True:
        reply = receive()
        if not (reply.startswith("T") or reply.startswith("S")):
            return reply


resumed = False
try:
    s.sendall(b"+")
    s.sendall(b"\x03")
    receive()
    before = bytes.fromhex(command(f"m{address:x},{len(expected):x}"))
    if before != expected:
        raise RuntimeError(f"refusing unexpected value {before.hex()}")
    reply = command(f"M{address:x},{len(replacement):x}:{replacement.hex()}")
    if reply != "OK":
        raise RuntimeError(f"write failed: {reply}")
    after = bytes.fromhex(command(f"m{address:x},{len(replacement):x}"))
    if after != replacement:
        raise RuntimeError(f"readback mismatch {after.hex()}")
    print(f"memory {address:#x}: {before.hex()} -> {after.hex()}")
finally:
    try:
        send("c")
        resumed = True
    finally:
        s.close()
    if not resumed:
        print("warning: guest resume was not sent", file=sys.stderr)
