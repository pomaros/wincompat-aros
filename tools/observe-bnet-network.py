#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bounded CEF network metadata capture; excludes headers, bodies and URL queries."""
import argparse
import concurrent.futures
import importlib.util
import json
import hashlib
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


def capture(target, seconds, out, attempt=1):
    count = 0
    enabled = False
    result = {'target': target['id'], 'type': target.get('type'), 'attempt': attempt}
    with (out / (target['id'] + f'-{attempt}.jsonl')).open('w') as log:
        def event(message):
            nonlocal count, enabled
            if message.get('id') == 1:
                enabled = 'result' in message
                print(json.dumps({'target': target['id'], 'network_enabled': enabled}), flush=True)
                return
            if message.get('id') == 2:
                result['runtime_enabled'] = 'result' in message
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
            elif method == 'Runtime.exceptionThrown':
                detail = p.get('exceptionDetails', {})
                exception = detail.get('exception', {})
                row.update(error_class=exception.get('className'),
                           browser_time_ms=p.get('timestamp'),
                           script=address(detail.get('url', '')),
                           line=detail.get('lineNumber'), column=detail.get('columnNumber'))
            elif method == 'Runtime.consoleAPICalled' and p.get('type') in ('error', 'warning', 'assert'):
                # Error messages can contain tokens or account data. Retain
                # classes/categories and a correlation hash, never raw values.
                arguments = p.get('args', [])
                summary = ' '.join(str(a.get('value', a.get('description', ''))) for a in arguments)
                row.update(level=p.get('type'),
                           browser_time_ms=p.get('timestamp'),
                           error_classes=[a['className'] for a in arguments if a.get('subtype') == 'error' and a.get('className')],
                           errors=re.findall(r'net::ERR_[A-Z0-9_]+', summary),
                           timeout=bool(re.search(r'time.?out|timed out', summary, re.I)),
                           network=bool(re.search(r'network|fetch|http', summary, re.I)),
                           categories=[word for word in ('auth', 'token', 'bridge', 'fetch', 'bootstrap', 'connection')
                                       if re.search(word, summary, re.I)],
                           timeout_ms=re.findall(r'\b(\d{1,6})\s*(?:ms|milliseconds)\b', summary, re.I),
                           stack=[{'function': frame.get('functionName') if re.fullmatch(r'[\w.$ <>:-]{0,120}', frame.get('functionName', '')) else None,
                                   'script': address(frame.get('url', '')), 'script_id': frame.get('scriptId'),
                                   'line': frame.get('lineNumber'), 'column': frame.get('columnNumber')}
                                  for frame in p.get('stackTrace', {}).get('callFrames', [])[:6]],
                           message_sha256=hashlib.sha256(summary.encode()).hexdigest())
            else:
                return
            if count >= 10000:
                raise RuntimeError('network metadata event bound reached')
            count += 1
            log.write(json.dumps(row) + '\n')
            log.flush()
        try:
            reply = lab.cdp('Network.enable', {}, timeout=seconds + 15, target=target,
                            event_handler=event, after_reply=seconds,
                            before_commands=[('Runtime.enable', {})])
            result['state'] = 'CAPTURE_COMPLETED' if 'result' in reply else 'COMMAND_REJECTED'
        except EOFError:
            result['state'] = 'TARGET_OR_CONNECTION_CLOSED'
        except Exception as error:
            result.update(state='CAPTURE_FAILED', error_type=type(error).__name__)
    result.update(enabled=enabled, events=count)
    (out / (target['id'] + f'-{attempt}-result.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds', type=int, default=90)
    parser.add_argument('--out', type=Path, help='fresh host evidence directory')
    args = parser.parse_args()
    if not 1 <= args.seconds <= 300:
        parser.error('capture must last 1 to 300 seconds')
    state = lab.state()
    for key in ('deadline', 'proxy_deadline', 'runner_deadline', 'client_deadline'):
        if state.get(key, 0) < time.time() + args.seconds + 30:
            parser.error(key + ' does not cover the capture')
    out = args.out.expanduser().resolve() if args.out else lab.rundir() / ('network-' + str(time.time_ns()))
    out.mkdir(parents=True, mode=0o700, exist_ok=False)
    (out / 'capture-source.py').write_bytes(Path(__file__).read_bytes())
    (out / 'session-state.json').write_text(json.dumps(state, indent=2) + '\n')
    print(str(out), flush=True)
    deadline = time.monotonic() + args.seconds
    results, attempts, retry_at, active = [], {}, {}, {}
    discovery_errors = 0
    admission_limited = False
    session_changed = False
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        while time.monotonic() < deadline:
            if lab.state().get('session') != state.get('session'):
                session_changed = True
                break
            for identity, future in list(active.items()):
                if future.done():
                    result = future.result()
                    results.append(result)
                    del active[identity]
                    # A stale relay connection can fail once while the target
                    # still exists. Retry once, with a delay; never spin.
                    retry_at[identity] = time.monotonic() + 5
            try:
                with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=2) as response:
                    targets = [t for t in json.load(response) if t.get('type') in ('page', 'webview')
                               and t.get('webSocketDebuggerUrl')]
                for target in targets:
                    identity = target['id']
                    if identity in active or attempts.get(identity, 0) >= 2:
                        continue
                    if time.monotonic() < retry_at.get(identity, 0):
                        continue
                    if len(active) >= 4 or sum(attempts.values()) >= 16:
                        admission_limited = True
                        continue
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        break
                    attempt = attempts[identity] = attempts.get(identity, 0) + 1
                    active[identity] = pool.submit(capture, target, remaining, out, attempt)
            except Exception as error:
                discovery_errors += 1
                print(json.dumps({'discovery_error': type(error).__name__}), flush=True)
            time.sleep(min(1, max(0, deadline - time.monotonic())))
        for future in active.values():
            results.append(future.result())
    report = {'scope': 'discovered targets; bounded metadata, not HTTP bodies or application acceptance',
              'session_changed': session_changed or lab.state().get('session') != state.get('session'),
              'discovery_errors': discovery_errors, 'admission_limited': admission_limited,
              'limits': {'active_targets': 4, 'total_attempts': 16, 'attempts_per_target': 2},
              'targets': results}
    (out / 'result.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
