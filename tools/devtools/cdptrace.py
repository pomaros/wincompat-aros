#!/usr/bin/env python3
"""cdptrace.py HOST:PORT SECONDS CATEGORIES OUT.json: record a Chromium trace through the browser target."""
import json, sys, time, urllib.request, socket
from cdp import connect, send, recv
hp, secs, cats, out = sys.argv[1], float(sys.argv[2]), sys.argv[3], sys.argv[4]
v = json.load(urllib.request.urlopen(f'http://{hp}/json/version', timeout=10))
s, buf = connect(hp, '/' + v['webSocketDebuggerUrl'].split('/', 3)[3]); s.settimeout(2.0)
send(s, json.dumps({'id': 1, 'method': 'Tracing.start', 'params': {'categories': cats, 'transferMode': 'ReportEvents'}}))
t0 = time.time(); ended = False; events = []; done = False
while not done and time.time() - t0 < secs + 90:
    if not ended and time.time() - t0 > secs: send(s, json.dumps({'id': 2, 'method': 'Tracing.end'})); ended = True
    try: t, buf = recv(s, buf)
    except socket.timeout: continue
    o = json.loads(t)
    if o.get('method') == 'Tracing.dataCollected': events += o['params']['value']
    elif o.get('method') == 'Tracing.tracingComplete': done = True
    elif 'error' in o: print(o)
json.dump(events, open(out, 'w')); print(len(events), 'events', 'complete' if done else 'INCOMPLETE')
