#!/usr/bin/env python3
"""cdp.py HOST:PORT METHOD [JSON params] [--shot FILE]: one DevTools call on the first page, stdlib only."""
import base64, json, os, socket, struct, sys, urllib.request
def connect(hostport, path):
    h, p = hostport.split(':'); s = socket.create_connection((h, int(p)), 10); s.settimeout(float(os.environ.get('CDP_TIMEOUT', '20')))
    key = base64.b64encode(os.urandom(16)).decode()
    s.sendall(f"GET {path} HTTP/1.1\r\nHost: {hostport}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
    b = b''
    while b'\r\n\r\n' not in b: b += s.recv(4096)
    assert b' 101 ' in b.split(b'\r\n')[0], b[:200]
    return s, b.split(b'\r\n\r\n', 1)[1]
def send(s, text):
    d = text.encode(); m = os.urandom(4); n = len(d)
    h = bytes([0x81]) + (bytes([0x80 | n]) if n < 126 else bytes([0x80 | 126]) + struct.pack('>H', n) if n < 65536 else bytes([0x80 | 127]) + struct.pack('>Q', n))
    s.sendall(h + m + bytes(c ^ m[i % 4] for i, c in enumerate(d)))
def recv(s, buf):
    def need(k):
        nonlocal buf
        while len(buf) < k: 
            c = s.recv(65536)
            if not c: raise EOFError
            buf += c
        r, buf = buf[:k], buf[k:]; return r
    out = b''
    while True:
        a, b = need(2); n = b & 127
        if n == 126: n = struct.unpack('>H', need(2))[0]
        elif n == 127: n = struct.unpack('>Q', need(8))[0]
        out += need(n)
        if a & 0x80: return out.decode('utf-8', 'replace'), buf
def call(hostport, method, params=None, page=0):
    pages = json.load(urllib.request.urlopen(f'http://{hostport}/json', timeout=10))
    pages = [p for p in pages if p['type'] == 'page']
    path = '/devtools/page/' + pages[page]['id']
    s, buf = connect(hostport, path); send(s, json.dumps({'id': 1, 'method': method, 'params': params or {}}))
    while True:
        t, buf = recv(s, buf); o = json.loads(t)
        if o.get('id') == 1: s.close(); return o
if __name__ == '__main__':
    a = sys.argv[1:]; shot = None
    if '--shot' in a: i = a.index('--shot'); shot = a[i + 1]; del a[i:i + 2]
    r = call(a[0], a[1], json.loads(a[2]) if len(a) > 2 else None)
    if shot and 'result' in r and 'data' in r['result']: open(shot, 'wb').write(base64.b64decode(r['result']['data'])); print('saved', shot)
    else: print(json.dumps(r)[:int(os.environ.get('CDP_MAX', '3000'))])
