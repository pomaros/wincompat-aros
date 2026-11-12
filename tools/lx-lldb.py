#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Open lldb on a Linux process served by LinuxHost --gdb, with symbols.

lx-lldb.py PORT [--sysroot DIR] [--pid PID] [-o 'lldb command']... [--batch]

PORT is the host-side port forwarded to the stub. --sysroot is a host copy
of the guest's Linux tree with the same paths (/usr/lib/wine, /lib with the
loader the guest runs); lldb reads the program's library list from its
memory and takes each file from there. Default: Build/w-gdb-lab/sysroot.
--pid debugs another process of the session ("monitor procs" lists them).
Without --batch lldb stays interactive.

Breakpoints are hardware breakpoints: six at most, in any text.
"""
import argparse, binascii, os, socket, tempfile, time
from pathlib import Path

BASE = Path(__file__).resolve().parents[2]

def monitor(port, command):
    """One monitor command on a connection of its own."""
    s = socket.create_connection(('127.0.0.1', port), timeout=15)
    def exchange(packet):
        s.sendall(b'$' + packet + b'#' + b'%02x' % (sum(packet) & 255))
        data = b''
        while b'#' not in data or len(data) < data.index(b'#') + 3:
            d = s.recv(65536)
            if not d:
                break
            data = (data + d).lstrip(b'+')
        s.sendall(b'+')
        return data[1:data.index(b'#')] if b'#' in data else b''
    reply = exchange(b'qRcmd,' + binascii.hexlify(command.encode()))
    exchange(b'D')
    s.close()
    time.sleep(0.5)     # the stub takes the next connection after this one is closed
    try:
        return binascii.unhexlify(reply).decode(errors='replace')
    except binascii.Error:
        return ''

def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('port', type=int)
    a.add_argument('--sysroot', type=Path, default=BASE / 'Build/w-gdb-lab/sysroot')
    a.add_argument('--pid', type=int)
    a.add_argument('-o', action='append', default=[], dest='commands')
    a.add_argument('--batch', action='store_true')
    args = a.parse_args()
    if args.pid:
        print(monitor(args.port, f'target {args.pid}').strip())
    exe = monitor(args.port, 'exe').strip()
    local = args.sysroot / os.path.normpath(exe).lstrip('/') if exe else None
    script = tempfile.NamedTemporaryFile('w', suffix='.lldb', delete=False)
    script.write(f'platform select --sysroot "{args.sysroot}" remote-linux\n'
                 + (f'target create "{local}"\n' if local and local.exists() else '')
                 + f'gdb-remote 127.0.0.1:{args.port}\n' + '\n'.join(args.commands) + '\n')
    script.close()
    cmd = ['lldb'] + (['-b'] if args.batch else []) + ['-s', script.name]
    os.execvp(cmd[0], cmd)

main()
