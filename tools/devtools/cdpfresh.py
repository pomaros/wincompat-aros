#!/usr/bin/env python3
"""cdpfresh.py HOST:PORT SECONDS: crash the page's renderer, reload it in a new process and
print its network events; every 20 s the requests still pending."""
import json, sys, time, urllib.request, socket
from cdp import connect, send, recv
hp = sys.argv[1]; secs = float(sys.argv[2])
def page():
    return [p for p in json.load(urllib.request.urlopen(f'http://{hp}/json', timeout=10)) if p['type'] == 'page'][0]
s, buf = connect(hp, '/devtools/page/' + page()['id']); s.settimeout(3)
send(s, json.dumps({'id': 1, 'method': 'Page.crash'}))
try:
    while True: t, buf = recv(s, buf)
except Exception: pass
s.close(); time.sleep(2)
s, buf = connect(hp, '/devtools/page/' + page()['id']); s.settimeout(1.0)
n = 0
for m in ['Network.enable', 'Page.enable', 'Page.reload']:
    n += 1; send(s, json.dumps({'id': n, 'method': m, 'params': {}}))
t0 = time.time(); urls = {}; pending = {}; last = t0
while time.time() - t0 < secs:
    if time.time() - last > 20:
        last = time.time()
        print(f"{time.time() - t0:7.2f} PENDING {len(pending)}: " + ' | '.join(f"{u[-34:]}+{time.time() - t0 - b:.0f}s" for u, b in list(pending.values())[:8]), flush=True)
    try: t, buf = recv(s, buf)
    except socket.timeout: continue
    except EOFError: print('closed'); break
    o = json.loads(t); m = o.get('method'); p = o.get('params', {})
    if not m: continue
    rid = p.get('requestId', ''); now = time.time() - t0
    if m == 'Network.requestWillBeSent':
        urls[rid] = p['request']['url'][-70:]; pending[rid] = (urls[rid], now)
        if '/icons/' in urls[rid] or urls[rid].endswith('.svg'): continue
        line = urls[rid]
    elif m == 'Network.responseReceived': line = f"{urls.get(rid, rid)} status {p['response'].get('status')}"
    elif m == 'Network.loadingFinished':
        b = pending.pop(rid, (None, now))[1]; line = f"{urls.get(rid, rid)} bytes {p.get('encodedDataLength')} after {now - b:.1f}s"
        if now - b < 1 and ('/icons/' in urls.get(rid, '') or urls.get(rid, '').endswith('.svg')): continue
    elif m == 'Network.loadingFailed': pending.pop(rid, None); line = f"{urls.get(rid, rid)} {p.get('errorText')}"
    elif m in ('Page.domContentEventFired', 'Page.loadEventFired', 'Page.frameNavigated', 'Page.frameStartedLoading', 'Page.frameStoppedLoading'): line = ''
    else: continue
    print(f"{now:7.2f} {m.split('.')[1]:22s} {line}", flush=True)
