#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Stop the QEMU guest through its GDB stub, print every CPU's state, resume.
usage: rsp-snapshot.py PORT [ADDR LEN]...  (optional memory dumps)"""
import socket, sys

s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), timeout=20)
buf = b''
def send(p):
    s.sendall(b'$%s#%02x' % (p.encode(), sum(p.encode()) & 255))
def receive():
    global buf
    while True:
        while b'$' not in buf or b'#' not in buf[buf.index(b'$'):] or len(buf) < buf.index(b'#', buf.index(b'$')) + 3:
            buf += s.recv(65536)
        start = buf.index(b'$'); end = buf.index(b'#', start)
        body = buf[start + 1:end].decode(); buf = buf[end + 3:]
        s.sendall(b'+')
        return body
def cmd(p):
    send(p)
    while True:
        r = receive()
        if r.startswith('T') or r.startswith('S'):
            if p in ('?',) or p.startswith('vCont'): return r
            continue
        return r
s.sendall(b'+')
print('supported:', cmd('qSupported:multiprocess+')[:60])
send('?')
print('stop:', receive())
threads = []
r = cmd('qfThreadInfo')
while r.startswith('m'):
    threads += r[1:].split(',')
    r = cmd('qsThreadInfo')
import re
names=[]
try:
    xmlbuf=''
    off=0
    while True:
        r=cmd(f'qXfer:features:read:target.xml:{off:x},fff')
        xmlbuf+=r[1:]; off+=len(r)-1
        if r[0]=='l': break
    incs=re.findall(r'href="([^"]+)"',xmlbuf)
    for inc in incs:
        off=0;body=''
        while True:
            r=cmd(f'qXfer:features:read:{inc}:{off:x},fff'); body+=r[1:]; off+=len(r)-1
            if r[0]=='l': break
        names+=re.findall(r'<reg name="([^"]+)"[^>]*regnum="(\d+)"',body)
except Exception as e: print('xml',e)
want={n:int(i) for n,i in names if n.upper() in ('ESR_EL1','FAR_EL1','ELR_EL1','SPSR_EL1','VBAR_EL1','TTBR0_EL1','TCR_EL1','CNTV_CTL_EL0','CNTV_CVAL_EL0','CNTVCT_EL0','CNTP_CTL_EL0','CNTP_CVAL_EL0','CNTPCT_EL0','DAIF')}
for t in threads:
    cmd('Hg' + t)
    raw = cmd('g')
    regs = [int.from_bytes(bytes.fromhex(raw[i * 16:(i + 1) * 16]), 'little') for i in range(33)]
    cpsr = int.from_bytes(bytes.fromhex(raw[33 * 16:33 * 16 + 8]), 'little')
    print(f'thread {t}: pc={regs[32]:#x} sp={regs[31]:#x} lr={regs[30]:#x} cpsr={cpsr:#x} EL{(cpsr >> 2) & 3}')
    print('  ' + ' '.join(f'x{i}={regs[i]:#x}' for i in range(0, 30)))
    # frame-pointer walk (EL1 kernel frames)
    fp, chain = regs[29], []
    for _ in range(12):
        if not fp or fp & 7: break
        m = cmd(f'm{fp:x},10')
        if not m or m.startswith('E'): break
        nfp = int.from_bytes(bytes.fromhex(m[:16]), 'little'); lr = int.from_bytes(bytes.fromhex(m[16:32]), 'little')
        chain.append(lr); fp = nfp
    print('  frames ' + ' '.join(f'{x:#x}' for x in chain))
    for n,i in want.items():
        v=cmd(f'p{i:x}')
        print(f'  {n}={int.from_bytes(bytes.fromhex(v),"little"):#x}' if v and not v.startswith('E') else f'  {n}=?')
for i in range(2, len(sys.argv) - 1, 2):
    a, n = int(sys.argv[i], 16), int(sys.argv[i + 1], 0)
    print(f'mem {a:#x}: {cmd(f"m{a:x},{n:x}")}')
send('D;1') if False else send('c')
s.close()
