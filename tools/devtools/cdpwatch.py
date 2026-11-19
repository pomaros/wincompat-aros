#!/usr/bin/env python3
"""cdpwatch.py HOST:PORT SECONDS [reload]: print Network/Page events of the first page with relative times."""
import json, sys, time, urllib.request, socket
from cdp import connect, send, recv
hp = sys.argv[1]; secs = float(sys.argv[2])
pages = [p for p in json.load(urllib.request.urlopen(f'http://{hp}/json', timeout=10)) if p['type'] == 'page']
s, buf = connect(hp, '/devtools/page/' + pages[0]['id']); s.settimeout(1.0)
n = 0
cmds = [('Network.enable', {}), ('Page.enable', {}), ('Runtime.enable', {}), ('Log.enable', {})]
if 'nocache' in sys.argv: cmds += [('Network.setCacheDisabled', {'cacheDisabled': True}), ('Page.reload', {'ignoreCache': True})]
elif 'reload' in sys.argv: cmds += [('Page.reload', {})]
for m, prm in cmds:
    n += 1; send(s, json.dumps({'id': n, 'method': m, 'params': prm}))
t0 = time.time(); urls = {}
while time.time() - t0 < secs:
    try: t, buf = recv(s, buf)
    except socket.timeout: continue
    except EOFError: print('closed'); break
    o = json.loads(t); m = o.get('method'); p = o.get('params', {})
    if not m: continue
    rid = p.get('requestId', '')
    if m == 'Network.requestWillBeSent': urls[rid] = p['request']['url'][-70:]; line = urls[rid]
    elif m == 'Network.responseReceived': line = f"{urls.get(rid, rid)} status {p['response'].get('status')} {p['response'].get('mimeType')}"
    elif m == 'Network.loadingFinished': line = f"{urls.get(rid, rid)} bytes {p.get('encodedDataLength')}"
    elif m == 'Network.loadingFailed': line = f"{urls.get(rid, rid)} {p.get('errorText')}"
    elif m in ('Network.dataReceived','Network.requestServedFromCache','Network.requestWillBeSentExtraInfo','Network.responseReceivedExtraInfo'): continue
    elif m in ('Runtime.consoleAPICalled',): line = ' '.join(str(a.get('value', a.get('description', '')))[:120] for a in p.get('args', []))[:200]
    elif m == 'Log.entryAdded': line = (p['entry'].get('text', '') + ' ' + p['entry'].get('url', ''))[:200]
    elif m == 'Runtime.exceptionThrown': line = json.dumps(p.get('exceptionDetails', {}))[:300]
    elif m.startswith('Runtime.executionContext') or m.startswith('Network.webSocketFrame') : continue
    else: line = json.dumps(p)[:140]
    print(f"{time.time() - t0:7.2f} {m.split('.')[1]:22s} {line}", flush=True)
