#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Hardware breakpoint watch on the QEMU guest: on each hit print x0..x7,
lr, and the C strings that chosen registers point to, then continue.
Drains stale stop replies first and always removes the breakpoint and
resumes the guest on exit.
usage: rsp-watch.py PORT ADDR [--hits N] [--str REG]... [--timeout S]"""
import argparse, socket, sys, time
ap = argparse.ArgumentParser()
ap.add_argument('port', type=int); ap.add_argument('addr')
ap.add_argument('--hits', type=int, default=20)
ap.add_argument('--str', action='append', default=[])
ap.add_argument('--timeout', type=int, default=3600)
a = ap.parse_args()
addr = int(a.addr, 16)
s = socket.create_connection(('127.0.0.1', a.port), timeout=10)
buf = b''
def send(p): s.sendall(b'$%s#%02x' % (p.encode(), sum(p.encode()) & 255))
def recv(timeout=10):
    global buf
    s.settimeout(timeout)
    while True:
        if b'$' in buf:
            st = buf.index(b'$')
            if b'#' in buf[st:]:
                e = buf.index(b'#', st)
                if len(buf) >= e + 3:
                    body = buf[st + 1:e].decode(); buf = buf[e + 3:]; s.sendall(b'+'); return body
        buf += s.recv(65536)
def drain():
    global buf
    s.settimeout(0.5)
    try:
        while True:
            d = s.recv(65536)
            if not d: break
            buf += d
    except Exception: pass
    buf = b''
def cmd(p):
    send(p)
    while True:
        r = recv()
        if r.startswith('T') or r.startswith('S'): continue  # stale stop reply
        return r
s.sendall(b'+')
drain()
s.sendall(b'\x03')            # stop, so the session starts from a known state
try: recv(5)
except Exception: pass
drain()
cmd('qSupported:multiprocess+')
print('Z1', cmd('Z1,%x,4' % addr), flush=True)
def regs():
    r = cmd('g')
    return [int.from_bytes(bytes.fromhex(r[i*16:(i+1)*16]), 'little') for i in range(33)]
def cstr(p, n=200):
    r = cmd('m%x,%x' % (p, n))
    if r.startswith('E'): return '?'
    return bytes.fromhex(r).split(b'\0')[0].decode('latin1')
hits = 0
end = time.time() + a.timeout
try:
    while hits < a.hits and time.time() < end:
        send('c')
        stop = recv(max(1, int(end - time.time())))
        while not (stop.startswith('T') or stop.startswith('S')): stop = recv(max(1, int(end - time.time())))
        if 'thread:' in stop:
            cmd('Hg' + stop.split('thread:', 1)[1].split(';', 1)[0])
        v = regs()
        if v[32] != addr:
            continue  # another stop (e.g. our own interrupt)
        hits += 1
        out = f'hit {hits} lr={v[30]:#x} ' + ' '.join(f'x{i}={v[i]:#x}' for i in range(8))
        for r in a.str:
            out += f' {r}="{cstr(v[int(r[1:])])}"'
        print(out, flush=True)
finally:
    try:
        s.sendall(b'\x03'); time.sleep(0.3); drain()
        print('z1', cmd('z1,%x,4' % addr), flush=True)
        send('c'); time.sleep(0.2)
    except Exception as e:
        print('cleanup', e, flush=True)
