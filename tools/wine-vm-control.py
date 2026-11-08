#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Local control/transfer for an owned persistent QEMU Wine development guest."""
import argparse,hashlib,json,os,select,socket,struct,time,zlib
from pathlib import Path
HEADER=struct.Struct('<IIII')
def receive(s,n):
    data=bytearray()
    while len(data)<n:
        part=s.recv(min(n-len(data),65536))
        if not part:raise EOFError('guest transport closed')
        data.extend(part)
    return bytes(data)
def guest_path(value):
    name=value.encode('ascii')
    if (not 0<len(name)<256 or b'\0' in name or '..' in value or
        '\n' in value or '\r' in value or
        not value.startswith(('VMWORK0:', 'RAM:WDev/'))):
        raise ValueError('guest path must use exact VMWORK0: or RAM:WDev/ prefix without traversal/control characters')
    return name
def response(s):
    status,size,crc,result=HEADER.unpack(receive(s,16))
    if status:raise RuntimeError(f'guest status {status:#x}, native error {result}')
    return {'bytes':size,'crc32':f'{crc:08x}','command_rc':result}
def serve(out):
    out=out.resolve();out.mkdir(parents=True,exist_ok=False)
    tcp=socket.socket();tcp.bind(('127.0.0.1',18861));tcp.listen(1)
    local=socket.socket(socket.AF_UNIX);local.bind(str(out/'control.sock'));local.listen(4)
    (out/'server.json').write_text(json.dumps({'pid':os.getpid(),'port':18861,'scope':'Local development transport only; no Windows TCP/HTTPS acceptance'},indent=2)+'\n')
    guest=None;count=0
    print(json.dumps({'control':str(out/'control.sock'),'pid':os.getpid()}),flush=True)
    try:
        while True:
            ready,_,_=select.select([tcp,local],[],[],30)
            if tcp in ready:
                candidate,_=tcp.accept();candidate.settimeout(120)
                hello=HEADER.unpack(receive(candidate,16))
                if hello!=(0x57444556,1,0,0):candidate.close();continue
                if guest:guest.close()
                guest=candidate;(out/'connected.json').write_text(json.dumps({'at':time.time(),'protocol':1})+'\n');print('guest connected',flush=True)
            if local not in ready:continue
            client,_=local.accept();client.settimeout(120)
            result={};started=time.monotonic()
            try:
                raw=bytearray()
                while b'\n' not in raw:
                    part=client.recv(4096)
                    if not part:raise EOFError('control request missing')
                    raw.extend(part)
                    if len(raw)>8192:raise ValueError('control request too large')
                request=json.loads(raw.split(b'\n',1)[0]);op=request['op']
                if not guest:raise RuntimeError('guest not connected')
                if op=='put':
                    source=Path(request['source']).resolve(strict=True);destination=request['destination'];name=guest_path(destination);length=source.stat().st_size
                    if not source.is_file() or not 0<len(name)<256 or length>512*1024*1024:raise ValueError('invalid upload')
                    sha=hashlib.sha256();crc=0
                    with source.open('rb') as f:
                        while block:=f.read(1024*1024):sha.update(block);crc=zlib.crc32(block,crc)
                    guest.sendall(HEADER.pack(1,length,crc,len(name))+name)
                    with source.open('rb') as f:
                        while block:=f.read(65536):guest.sendall(block)
                    result=response(guest)
                    if result['bytes']!=length or result['crc32']!=f'{crc:08x}':raise RuntimeError('guest readback differs')
                    result.update(source=str(source),destination=destination,sha256=sha.hexdigest())
                elif op=='run':
                    command=request['command'].encode('ascii')
                    if not 0<len(command)<1024 or b'\0' in command:raise ValueError('invalid command')
                    guest.sendall(HEADER.pack(2,len(command),0,0)+command);result=response(guest)
                elif op=='get':
                    name=guest_path(request['source'])
                    guest.sendall(HEADER.pack(5,0,0,len(name))+name)
                    status,size,crc,_=HEADER.unpack(receive(guest,16))
                    if status:raise RuntimeError('guest file unavailable')
                    data=receive(guest,size) if size else b''
                    if zlib.crc32(data)!=crc:raise RuntimeError('transfer crc differs')
                    Path(request['destination']).write_bytes(data);result={'bytes':size}
                elif op in ('ping','close'):
                    guest.sendall(HEADER.pack(3 if op=='ping' else 4,0,0,0));result=response(guest)
                    if op=='close':guest.close();guest=None
                else:raise ValueError('unknown operation')
                result['result']='DELIVERED' if op=='put' else 'COMMAND_RESULT'
            except Exception as e:result={'result':'ERROR','error':str(e)}
            result['elapsed_seconds']=round(time.monotonic()-started,3);count+=1
            (out/f'operation-{count:04d}.json').write_text(json.dumps({'request':locals().get('request'),**result},indent=2)+'\n')
            try:
                client.sendall((json.dumps(result)+'\n').encode())
            except (BrokenPipeError,ConnectionResetError,TimeoutError):
                # A caller can time out before a slow guest transfer completes.
                # Its departure must not kill the persistent control server.
                print('control client disconnected before reply',flush=True)
            finally:
                client.close()
    finally:
        if guest:guest.close()
        tcp.close();local.close();(out/'control.sock').unlink(missing_ok=True)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',type=Path);p.add_argument('--control',type=Path)
    p.add_argument('op',choices=['serve','put','get','run','ping','close']);p.add_argument('values',nargs='*');a=p.parse_args()
    if a.op=='serve':
        if not a.out:p.error('serve requires --out')
        serve(a.out);return
    if not a.control:p.error('--control is required')
    request={'op':a.op}
    if a.op=='put':
        if len(a.values)!=2:p.error('put needs SOURCE DESTINATION')
        guest_path(a.values[1])
        request.update(source=str(Path(a.values[0]).resolve()),destination=a.values[1])
    if a.op=='get':
        if len(a.values)!=2:p.error('get needs GUESTPATH HOSTPATH')
        guest_path(a.values[0])
        request.update(source=a.values[0],destination=str(Path(a.values[1]).resolve()))
    if a.op=='run':
        if len(a.values)!=1:p.error('run needs one quoted guest command')
        request['command']=a.values[0]
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(150);s.connect(str(a.control));s.sendall((json.dumps(request)+'\n').encode());reply=b''
        while not reply.endswith(b'\n'):
            part=s.recv(8192)
            if not part:raise EOFError('control server closed before reply')
            reply+=part
    print(reply.decode().strip());raise SystemExit(json.loads(reply)['result']=='ERROR')
if __name__=='__main__':main()
