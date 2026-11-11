#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bounded CEF network metadata capture; excludes headers, bodies and URL queries."""
import argparse
import concurrent.futures
import importlib.util
import json
import re
import time
import urllib.request
from urllib.parse import urlsplit
from pathlib import Path

spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)


def address(value):
    u = urlsplit(value)
    # Never retain data/blob payloads, credentials, query strings or fragments.
    if u.scheme not in ('http', 'https', 'resources'):
        return {'scheme': u.scheme}
    return {'scheme': u.scheme, 'host': u.hostname, 'path': u.path}


def capture(target, seconds, out):
    count = 0
    enabled = False
    result = {'target': target['id'], 'type': target.get('type')}
    with (out / (target['id'] + '.jsonl')).open('w') as log:
        def event(message):
            nonlocal count, enabled
            if message.get('id') == 1:
                enabled = 'result' in message
                print(json.dumps({'target': target['id'], 'network_enabled': enabled}), flush=True)
                return
            method = message.get('method', '')
            p = message.get('params', {})
            row = {'event': method, 'request': p.get('requestId'), 'host_time': time.time()}
            if method == 'Network.requestWillBeSent':
                request = p.get('request', {})
                row.update(url=address(request.get('url', '')), method=request.get('method'),
                           timestamp=p.get('timestamp'), resource_type=p.get('type'))
                if 'redirectResponse' in p:
                    row['redirect_status'] = p['redirectResponse'].get('status')
            elif method == 'Network.responseReceived':
                response = p.get('response', {})
                row.update(url=address(response.get('url', '')), status=response.get('status'),
                           protocol=response.get('protocol'), disk_cache=response.get('fromDiskCache'),
                           service_worker=response.get('fromServiceWorker'))
                timing = response.get('timing', {})
                row['timing'] = {k: timing[k] for k in ('requestTime', 'dnsStart', 'dnsEnd',
                    'connectStart', 'connectEnd', 'sslStart', 'sslEnd', 'sendStart', 'sendEnd',
                    'receiveHeadersEnd') if k in timing}
            elif method == 'Network.loadingFailed':
                row.update(errors=re.findall(r'net::ERR_[A-Z0-9_]+', p.get('errorText', '')),
                           cancelled=p.get('canceled'), blocked_reason=p.get('blockedReason'))
            elif method == 'Network.loadingFinished':
                row.update(timestamp=p.get('timestamp'), encoded_bytes=p.get('encodedDataLength'))
            else:
                return
            if count >= 10000:
                raise RuntimeError('network metadata event bound reached')
            count += 1
            log.write(json.dumps(row) + '\n')
            log.flush()
        try:
            reply = lab.cdp('Network.enable', {}, timeout=seconds + 15, target=target,
                            event_handler=event, after_reply=seconds)
            result['state'] = 'CAPTURE_COMPLETED' if 'result' in reply else 'COMMAND_REJECTED'
        except EOFError:
            result['state'] = 'TARGET_OR_CONNECTION_CLOSED'
        except Exception as error:
            result.update(state='CAPTURE_FAILED', error_type=type(error).__name__)
    result.update(enabled=enabled, events=count)
    (out / (target['id'] + '-result.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds', type=int, default=90)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 300:
        parser.error('capture must last 1 to 300 seconds')
    state = lab.state()
    for key in ('deadline', 'proxy_deadline', 'runner_deadline', 'client_deadline'):
        if state.get(key, 0) < time.time() + args.seconds + 30:
            parser.error(key + ' does not cover the capture')
    with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=5) as response:
        targets = [t for t in json.load(response) if t.get('type') in ('page', 'webview')
                   and t.get('webSocketDebuggerUrl')]
    if not targets or len(targets) > 4:
        parser.error('expected one to four page/webview targets')
    out = lab.rundir() / ('network-' + str(time.time_ns()))
    out.mkdir()
    (out / 'capture-source.py').write_bytes(Path(__file__).read_bytes())
    (out / 'session-state.json').write_text(json.dumps(state, indent=2) + '\n')
    print(str(out), flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(lambda t: capture(t, args.seconds, out), targets))
    # Recreated targets require another explicit capture; they are not silently covered.
    report = {'scope': 'initial targets only; metadata, not HTTP bodies or application acceptance',
              'session_changed': lab.state().get('session') != state.get('session'), 'targets': results}
    (out / 'result.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
