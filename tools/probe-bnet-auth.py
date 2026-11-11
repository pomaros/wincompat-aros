#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Measure one Battle.net content auth bridge request without retaining its token."""
import argparse
import importlib.util
import json
import time
import urllib.request
from pathlib import Path
from urllib.parse import urlsplit

spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)

PROBE = r'''(()=>{
 if(window.__authProbe && !window.__authProbe.done) return {busy:true};
 const p=window.__authProbe={started:performance.now(),events:[],done:false};
 const add=(phase,extra={})=>p.events.push({phase,ms:performance.now()-p.started,...extra});
 const source=location.pathname.replace(/\/+$/,'').endsWith('/homepage')?'ContentHomepage':'browser';
 let handler,bridge,timer,applicationTimer;
 const finish=phase=>{if(p.done)return;add(phase);p.done=true;clearTimeout(timer);
   clearTimeout(applicationTimer);
   if(handler&&bridge)bridge.off('CrossBrowserMessageReceived',handler)};
 timer=setTimeout(()=>finish('deadline'),30000);
 applicationTimer=setTimeout(()=>add('application_deadline'),1500);
 add('start',{phoenix:!!window.phoenix});
 if(!window.phoenix){finish('missing_bridge');return {installed:true}}
 try {window.phoenix.connect(()=>{
   if(p.done)return;
   add('connected');bridge=window.phoenix.crossBrowser;
   handler=e=>{const m=e&&e.message;if(!m||m.type!=='PHX:authTokenResult')return;
     const matches=m.source_hint==='PhoenixHome'&&m.target_hint===source;
     add('auth_result',{matches,hasToken:!!(m.data&&m.data.token)});
     if(matches)finish('complete');
   };
   try {
     bridge.on('CrossBrowserMessageReceived',handler);
     add('send');bridge.postCrossBrowserMessage('PHX:authToken',{},source,'PhoenixHome');
   } catch(e){finish('bridge_exception')}
 })} catch(e){finish('connect_exception')}
 return {installed:true};
})()'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wait', type=int, default=120, help='discovery bound, 1–300 seconds')
    parser.add_argument('--target', help='optional exact content webview ID')
    args = parser.parse_args()
    if not 1 <= args.wait <= 300:
        parser.error('wait must be between 1 and 300 seconds')
    state = lab.state()
    for key in ('deadline', 'runner_deadline', 'client_deadline', 'proxy_deadline'):
        if state.get(key, 0) < time.time() + args.wait + 70:
            parser.error(key + ' does not cover the probe')
    out = lab.rundir() / ('auth-probe-' + str(time.time_ns()))
    out.mkdir()
    (out / 'probe-source.py').write_bytes(Path(__file__).read_bytes())
    (out / 'session-state.json').write_text(json.dumps(state, indent=2))
    result = {'state': 'NO_CONTENT_TARGET', 'scope': 'diagnostic auth bridge request; not app acceptance',
              'correlation': 'source/target only; shared channel has no per-request ID'}
    print(out, flush=True)
    try:
        deadline = time.monotonic() + args.wait
        target = None
        while time.monotonic() < deadline:
            if lab.state().get('session') != state['session']:
                raise RuntimeError('session changed')
            try:
                with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=3) as response:
                    targets = json.load(response)
                for item in targets:
                    url = urlsplit(item.get('url', ''))
                    if (item.get('type') == 'webview' and url.hostname == 'content-ui.battle.net'
                            and ('/homepage' in url.path or '/product/' in url.path)
                            and (not args.target or item['id'] == args.target)):
                        target = item
                        break
            except (OSError, ValueError):
                pass
            if target:
                break
            time.sleep(min(5, max(0, deadline - time.monotonic())))
        if target:
            result['target'] = target['id']
            result['installation'] = lab.evaluate(PROBE, timeout=10, target=target)
            if result['installation'] != {'installed': True}:
                result['state'] = 'NOT_INSTALLED'
            else:
                result['state'] = 'OBSERVATION_INCOMPLETE'
                deadline = time.monotonic() + 40
                while time.monotonic() < deadline:
                    if lab.state().get('session') != state['session']:
                        raise RuntimeError('session changed')
                    value = lab.evaluate('window.__authProbe', timeout=5, target=target)
                    result['probe'] = value
                    if value and value.get('done'):
                        result['state'] = 'PROBE_FINISHED'
                        break
                    time.sleep(2)
    except Exception as error:
        result.update(state='PROBE_ERROR', error_type=type(error).__name__)
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)


if __name__ == '__main__':
    main()
