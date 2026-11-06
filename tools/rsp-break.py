#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Wait for a hardware breakpoint in the QEMU guest, print registers and memory, resume.
usage: rsp-break.py PORT ADDR [--hits N] [--deref REG:LEN]... [--mem ADDR:LEN]...
--deref x0:64 dumps LEN bytes at the address held in register x0; a second
level is written x0+8@:48 (dump 48 bytes at the pointer stored at x0+8)."""
import socket, sys, argparse

ap = argparse.ArgumentParser()
ap.add_argument('port', type=int); ap.add_argument('addr')
ap.add_argument('--hits', type=int, default=1)
ap.add_argument('--deref', action='append', default=[])
ap.add_argument('--timeout', type=int, default=900)
ap.add_argument('--far-range', help='LO:HI hex; report only frames (x1) whose FAR lies inside')
a = ap.parse_args()
s = socket.create_connection(('127.0.0.1', a.port), timeout=a.timeout)
buf = b''
def send(p): s.sendall(b'$%s#%02x' % (p.encode(), sum(p.encode()) & 255))
def receive():
    global buf
    while True:
        if b'$' in buf:
            st = buf.index(b'$')
            if b'#' in buf[st:]:
                e = buf.index(b'#', st)
                if len(buf) >= e + 3:
                    body = buf[st + 1:e].decode(); buf = buf[e + 3:]; s.sendall(b'+'); return body
        buf += s.recv(65536)
def cmd(p):
    send(p); return receive()
s.sendall(b'+')
cmd('qSupported:multiprocess+')
send('?'); receive()
def regs():
    r = cmd('g')
    v = [int.from_bytes(bytes.fromhex(r[i*16:(i+1)*16]), 'little') for i in range(34)]
    return v
def mem(addr, n):
    r = cmd('m%x,%x' % (addr, n))
    return bytes.fromhex(r) if r and not r.startswith('E') else None
addr = int(a.addr, 16)
print('Z1:', cmd('Z1,%x,4' % addr))
hit = 0
while hit < a.hits:
    send('c')
    stop = receive()
    while not (stop.startswith('T') or stop.startswith('S')): stop = receive()
    v = regs()
    if a.far_range:
        lo, hi = (int(x, 16) for x in a.far_range.split(':'))
        m = mem(v[1] + 280, 8)
        far = int.from_bytes(m, 'little') if m else -1
        if not lo <= far < hi: continue
    hit += 1
    print(f'hit {hit-1} stop {stop[:40]} pc={v[32]:#x} sp={v[31]:#x} lr={v[30]:#x} x18={v[18]:#x}')
    print('  ' + ' '.join(f'x{i}={v[i]:#x}' for i in range(8)))
    fp, chain = v[29], []
    for _ in range(12):
        m = mem(fp, 16)
        if not m: break
        nfp, ret = int.from_bytes(m[:8], 'little'), int.from_bytes(m[8:], 'little')
        chain.append(ret)
        if nfp <= fp: break
        fp = nfp
    print('  frames ' + ' '.join(f'{x:#x}' for x in chain))
    for d in a.deref:
        spec, n = d.split(':'); n = int(n, 0)
        if '@' in spec:
            reg, off = spec.rstrip('@').split('+'); p = mem(v[int(reg[1:])] + int(off, 0), 8)
            base = int.from_bytes(p, 'little') if p else 0
        elif '+' in spec:
            reg, off = spec.split('+'); base = v[int(reg[1:])] + int(off, 0)
        else:
            base = v[int(spec[1:])]
        m = mem(base, n)
        print(f'  [{d}] @{base:#x}: ' + (m.hex() if m else 'unreadable'))
print('z1:', cmd('z1,%x,4' % addr))
send('c')
s.close()
