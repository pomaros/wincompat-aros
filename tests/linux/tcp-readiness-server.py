#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Serve one bounded local TCP readiness fixture; optional port (default 18862)."""
import socket
import sys
import time

with socket.socket() as listener:
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("127.0.0.1", int(sys.argv[1]) if len(sys.argv) > 1 else 18862))
    listener.listen(1)
    listener.settimeout(30)
    print("READY", flush=True)
    connection, _ = listener.accept()
    with connection:
        connection.settimeout(15)
        chunk = bytes((i * 37 + 19) & 255 for i in range(1024))
        for _ in range(1024):
            connection.sendall(chunk)
            time.sleep(0.0002)
