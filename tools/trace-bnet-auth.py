#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Trace auth timing in root and Diablo without retaining token data.

One optional product reload is recorded. No auth requests are generated.
Each target keeps one DevTools connection for setup, reload and notifications;
new-document scripts belong to that session. JS wrappers expire in120seconds.
"""
import argparse
import concurrent.futures
import importlib.util
import json
import re
import shutil
import threading
import time
import urllib.request
from pathlib import Path
from urllib.parse import urlsplit

spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--seconds', type=int, default=40)
parser.add_argument('--reload-product', action='store_true')
parser.add_argument('--out', type=Path, required=True)
args = parser.parse_args()
if not 5 <= args.seconds <= 100:
    parser.error('capture must last5–100seconds within wrapper lifetime')
state = lab.state()
for key in ('deadline', 'runner_deadline', 'client_deadline', 'proxy_deadline'):
    if state.get(key, 0) < time.time()+args.seconds+70:
        parser.error(key+' does not cover capture and cleanup')
out = args.out.expanduser().resolve()
out.mkdir(parents=True, mode=0o700, exist_ok=False)
shutil.copy2(__file__, out/'capture-source.py')
source = Path(__file__).with_suffix('.js').read_text()
(out/'capture-source.js').write_text(source)
(out/'session-state.json').write_text(json.dumps(state, indent=2))
result = {'state': 'PREPARING', 'scope': __doc__, 'correlation': 'type/source/target only, no request ID'}
targets = {}
root_ready = threading.Event()
allowed = {'document_observed', 'armed', 'bridge_ready', 'connect_call', 'post', 'receive', 'stopped', 'instrumentation_failed'}


def capture(name, target):
    report = {'events': 0, 'setup': {}}
    with (out/(name+'.jsonl')).open('w') as log:
        def event(message):
            identity = message.get('id')
            if identity is not None and identity != 1:
                report['setup'][str(identity)] = 'result' in message
            if message.get('method') == 'Runtime.consoleAPICalled':
                params = message.get('params', {})
                values = [a.get('value') for a in params.get('args', [])]
                if (len(values) == 3 and values[0] == '__AROS_AUTH_CLOCK__' and
                    all(isinstance(v, (int, float)) for v in values[1:])):
                    row = {'phase': 'clock_calibration', 'host_time': time.time(),
                           'browser_wall_ms': params.get('timestamp'),
                           'wall_ms': values[1], 'local_ms': values[2]}
                    log.write(json.dumps(row)+'\n'); log.flush()
            if message.get('method') == 'Runtime.consoleAPICalled' and message.get('params', {}).get('type') in ('error', 'warning'):
                params = message['params']
                summary = ' '.join(str(a.get('value', a.get('description', ''))) for a in params.get('args', []))
                row = {'phase': 'console_error', 'host_time': time.time(), 'browser_wall_ms': params.get('timestamp'),
                       'auth': bool(re.search(r'auth|token', summary, re.I)),
                       'timeout_ms': re.findall(r'\b(\d{1,6})\s*(?:ms|milliseconds)\b', summary, re.I)}
                log.write(json.dumps(row)+'\n'); log.flush()
            if message.get('method') in ('Runtime.executionContextsCleared', 'Page.frameNavigated'):
                row = {'phase': message['method'], 'host_time': time.time()}
                log.write(json.dumps(row)+'\n'); log.flush()
            if message.get('method') != 'Runtime.bindingCalled': return
            params = message.get('params', {})
            payload = params.get('payload', '')
            if params.get('name') != '__arosAuthTraceRecord' or len(payload) > 2048: return
            try: raw = json.loads(payload)
            except (ValueError, TypeError): return
            if raw.get('phase') not in allowed: return
            row = {'phase': raw['phase'], 'host_time': time.time()}
            for key in ('wall_ms', 'local_ms'):
                if isinstance(raw.get(key), (int, float)): row[key] = raw[key]
            if isinstance(raw.get('ready'), bool): row['ready'] = raw['ready']
            if raw.get('type') in ('PHX:authToken', 'PHX:authTokenResult'): row['type'] = raw['type']
            for key in ('source', 'target'):
                if raw.get(key) in ('PhoenixHome', 'ContentHomepage', 'browser', 'other'): row[key] = raw[key]
            log.write(json.dumps(row)+'\n'); log.flush(); report['events'] += 1
            if name == 'root' and row['phase'] == 'armed': root_ready.set()
        calibrated_source = '(()=>{console.debug("__AROS_AUTH_CLOCK__",Date.now(),performance.now());return '+source+'})()'
        expression = calibrated_source
        if name == 'product' and args.reload_product:
            expression = '(()=>{const status='+calibrated_source+';if(!status.armed)return {installed:false};setTimeout(()=>location.reload(),750);return {installed:true,reload_scheduled:true}})()'
            (out/'action.json').write_text(json.dumps({'action': 'schedule one product reload if armed', 'host_time': time.time()}, indent=2))
        setup = [('Runtime.enable', {}), ('Runtime.addBinding', {'name': '__arosAuthTraceRecord'}), ('Page.enable', {}),
                 ('Page.addScriptToEvaluateOnNewDocument', {'source': calibrated_source})]
        try:
            reply = lab.cdp('Runtime.evaluate', {'expression': expression, 'returnByValue': True},
                            target=target, timeout=args.seconds+25, after_reply=args.seconds+(10 if name == 'root' else 0),
                            before_commands=setup, event_handler=event)
            report['reply'] = reply
            report['state'] = 'CAPTURE_COMPLETED' if 'result' in reply and 'exceptionDetails' not in reply['result'] else 'COMMAND_REJECTED'
        except Exception as error:
            report.update(state='CAPTURE_FAILED', error_type=type(error).__name__)
    return report


try:
    with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=5) as response:
        for target in json.load(response):
            url = urlsplit(target.get('url', ''))
            if url.scheme == 'resources' and url.hostname == 'home': targets['root'] = target
            if url.hostname == 'content-ui.battle.net' and '/product/diablo-4' in url.path: targets['product'] = target
    if set(targets) != {'root', 'product'}: raise RuntimeError('root and Diablo targets required')
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        root = pool.submit(capture, 'root', targets['root'])
        if not root_ready.wait(10): raise RuntimeError('root observer did not arm; no reload')
        product = pool.submit(capture, 'product', targets['product'])
        result['captures'] = {'root': root.result(), 'product': product.result()}
    result['state'] = 'CAPTURE_COMPLETED' if all(r['state'] == 'CAPTURE_COMPLETED' for r in result['captures'].values()) else 'CAPTURE_FAILED'
except BaseException as error:
    result.update(state='CAPTURE_FAILED', error_type=type(error).__name__, error=str(error))
finally:
    result['cleanup'] = {}
    for name, target in targets.items():
        try:
            lab.evaluate('window.__arosAuthTrace && window.__arosAuthTrace.stop()', target=target, timeout=5)
            result['cleanup'][name] = 'ACKNOWLEDGED'
        except Exception as error: result['cleanup'][name] = type(error).__name__
    result['targets'] = {name: target['id'] for name, target in targets.items()}
    (out/'result.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result), flush=True)
