#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Observe every CEF target and retain evidence when a renderer or thread fails.

Run after session, client and proxy. This measures responsiveness, not displayed FPS.
The VM stays running on completion or failure for inspection.
"""
import argparse, importlib.util, json, re, shutil, time, urllib.request
from pathlib import Path

spec = importlib.util.spec_from_file_location('bnet_lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--seconds', type=int, default=1800)
parser.add_argument('--install', action='store_true',
                    help='reserve the runner auxiliary slot for installed install-snapshot32.exe')
parser.add_argument('--out', type=Path, help='fresh host evidence directory, independent of the VM disk volume')
args = parser.parse_args()
if args.seconds <= 0:
    parser.error('duration must be positive')
state = lab.state()
for key in ('deadline', 'proxy_deadline', 'runner_deadline', 'client_deadline'):
    if state.get(key, 0) < time.time() + args.seconds + 60:
        parser.error(f'{key} does not cover observation plus 60 seconds')
session = state['session']
out = args.out.expanduser().resolve() if args.out else lab.rundir() / ('observe-' + str(int(time.time())))
out.mkdir(parents=True, mode=0o700, exist_ok=False)
shutil.copy2(__file__, out / 'observer-source.py')
(out / 'session-state.json').write_text(json.dumps(state, indent=2))
started = time.monotonic()
result = {'state': 'RUNNING', 'scope': 'CEF responsiveness and thread exits; not display FPS', 'seconds_required': args.seconds}
(out / 'result.json').write_text(json.dumps(result, indent=2))
seen_exits = set()
seen_io_errors = set()
previous_errors = set()
fatal_pattern = r'^.*\[LXOUT\].*:FATAL:[^\r\n]*'
seen_fatals = set(re.findall(fatal_pattern, (lab.PROFILE / 'runtime/serial.log').read_text(errors='replace'), re.M))
protocol_pattern = r'wine client error:[^\r\n]*'
seen_protocol_errors = set(re.findall(protocol_pattern, (lab.PROFILE / 'runtime/serial.log').read_text(errors='replace')))
capture_failures = 0
pending_snapshot = None
try:
    while time.monotonic() - started < args.seconds:
        tick = time.monotonic()
        row = {'elapsed': round(tick - started, 3), 'targets': []}
        # The guest disk is a sparse image: guest free space alone does not
        # establish that the host can back the next downloaded GB.
        usage = shutil.disk_usage(lab.PROFILE)
        row['host_storage'] = {'total': usage.total, 'used': usage.used, 'free': usage.free}
        if lab.state().get('session') != session or not lab.alive('qemu.pid'):
            result['state'] = 'SESSION_ENDED_OR_CHANGED'
            break
        errors = set()
        try:
            with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=5) as f:
                targets = json.load(f)
            for target in targets:
                if not target.get('webSocketDebuggerUrl'):
                    continue
                item = {k: target.get(k) for k in ('id', 'type', 'title', 'url')}
                before = time.monotonic()
                try:
                    item['reply'] = lab.cdp('Runtime.evaluate', {
                        'expression': '({ready:document.readyState,visible:document.visibilityState})',
                        'returnByValue': True}, timeout=3, target=target)
                    if 'error' in item['reply']:
                        errors.add(target['id'])
                except Exception as e:
                    item['error'] = str(e)
                    errors.add(target['id'])
                item['seconds'] = round(time.monotonic() - before, 3)
                row['targets'].append(item)
        except Exception as e:
            row['transport_error'] = str(e)
            errors.add('transport')
        # QMP screenshots work independently of CEF and the guest control agent.
        staged_shot = lab.shot('observe-' + str(time.time_ns()))
        retained_shot = out / ('screen-' + str(int(tick - started)) + '.png')
        shutil.move(str(staged_shot), retained_shot)
        row['screenshot'] = str(retained_shot)
        serial = (lab.PROFILE / 'runtime/serial.log').read_text(errors='replace')
        fatals = set(re.findall(fatal_pattern, serial, re.M))
        row['new_cef_fatals'] = sorted(fatals - seen_fatals)
        seen_fatals = fatals
        protocol_errors = set(re.findall(protocol_pattern, serial))
        row['new_wine_protocol_errors'] = sorted(protocol_errors - seen_protocol_errors)
        seen_protocol_errors = protocol_errors
        lost = []
        try:
            lab.control('get', f'VMWORK0:{session}-host.log', str(out / 'host.log'), timeout=15)
            log = (out / 'host.log').read_text(errors='replace')
            io_errors = set(re.findall(r'^\[LXFSIO\].*$', log, re.M))
            row['new_file_io_errors'] = sorted(io_errors - seen_io_errors)
            seen_io_errors = io_errors
            if args.install:
                if pending_snapshot:
                    name, submitted = pending_snapshot
                    try:
                        lab.control('get', lab.CEF + name + '.txt', str(out / (name + '.txt')), timeout=15)
                    except lab.ControlError as e:
                        if e.response.get('error') != 'guest file unavailable':
                            raise
                        row['install_snapshot_pending_seconds'] = round(time.monotonic() - submitted, 3)
                        if time.monotonic() - submitted > 120:
                            raise RuntimeError('installation snapshot did not complete in 120 seconds')
                    else:
                        report = (out / (name + '.txt')).read_text(errors='replace')
                        row['install_snapshot'] = name
                        row['install_storage_and_agent'] = report
                        if not re.search(r'\bresult=0\b', report):
                            raise RuntimeError('Agent snapshot failed; see retained report')
                        lab.control('get', lab.CEF + name + '.agent.log',
                                    str(out / (name + '.agent.log')), timeout=15)
                        pending_snapshot = None
                if not pending_snapshot:
                    name = 'install-' + str(time.time_ns())
                    lab.aux(f'C:\\cef-probe\\install-snapshot32.exe C:\\cef-probe\\{name}')
                    pending_snapshot = (name, time.monotonic())
            expected_mode = state.get('expected_mode')
            mode = re.search(r'^\[LX\] configuration served=(\d+) smp=(\d+) native_io=(\d+) audit=(\d+)$', log, re.M)
            if expected_mode:
                row['actual_mode'] = dict(zip(('served', 'smp', 'native_io', 'audit'), map(int, mode.groups()))) if mode else None
                if row['actual_mode'] != expected_mode:
                    result['state'] = 'EXECUTION_MODE_NOT_VERIFIED'
                    result['actual_mode'] = row['actual_mode']
                    break
            if state.get('expected_ntsync') is not None:
                sync = re.search(r'^\[LX\] ntsync enabled=(\d+)$', log, re.M)
                row['actual_ntsync'] = int(sync[1]) if sync else None
                if row['actual_ntsync'] != state['expected_ntsync']:
                    result['state'] = 'SYNCHRONIZATION_MODE_NOT_VERIFIED'
                    break
            exits = set(re.findall(r'^\[LXEXIT\].*$', log, re.M))
            row['new_thread_exits'] = sorted(exits - seen_exits)
            seen_exits = exits
            lost = [line for line in exits if ' ran 0 ' in line]
            row['failed_thread_runs'] = lost
            if lost or row['new_cef_fatals'] or row['new_wine_protocol_errors'] or row['new_file_io_errors'] or errors - previous_errors:
                stamp = str(int(tick - started))
                (out / ('host-event-' + stamp + '.log')).write_text(log)
                shutil.copy2(lab.PROFILE / 'runtime/serial.log', out / ('serial-event-' + stamp + '.log'))
                try:
                    lab.control('get', f'VMWORK0:{session}.log', str(out / ('wine-event-' + stamp + '.log')), timeout=15)
                except lab.ControlError as e:
                    # A fully received "not available" reply is expected
                    # before Wine creates its log. It is not a timeout and
                    # leaves the byte stream synchronized.
                    if e.response.get('error') != 'guest file unavailable':
                        raise
                    row['wine_capture_error'] = str(e)
            capture_failures = 0
        except (Exception, SystemExit) as e:
            row['capture_error'] = str(e)
            capture_failures += 1
        with (out / 'samples.jsonl').open('a') as f:
            f.write(json.dumps(row) + '\n')
        result.update(elapsed=round(time.monotonic() - started, 3), heartbeat_unix=time.time())
        (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps({'elapsed': row['elapsed'], 'targets': len(row['targets']), 'probe_errors': len(errors),
                          'failed_runs': len(lost), 'capture_error': row.get('capture_error')}), flush=True)
        previous_errors = errors
        if lost:
            result['state'] = 'CAPTURED_FAILED_THREAD_RUN'
            break
        if row['new_cef_fatals']:
            result['state'] = 'CAPTURED_CEF_FATAL'
            result['cef_fatals'] = row['new_cef_fatals']
            break
        if row['new_wine_protocol_errors']:
            result['state'] = 'CAPTURED_WINE_PROTOCOL_ERROR'
            result['wine_protocol_errors'] = row['new_wine_protocol_errors']
            break
        if capture_failures:
            # The guest protocol has no request IDs. After a timeout, another
            # request could consume a late response from the preceding one.
            # Preserve independent serial evidence and stop adding requests.
            shutil.copy2(lab.PROFILE / 'runtime/serial.log', out / 'serial-capture-failure.log')
            result['state'] = 'CAPTURE_TRANSPORT_FAILED'
            break
        time.sleep(max(0, min(30 - (time.monotonic() - tick), args.seconds - (time.monotonic() - started))))
    else:
        result['state'] = 'OBSERVATION_COMPLETED'  # not an acceptance verdict
except BaseException as e:
    result.update(state='OBSERVER_ERROR', error=repr(e))
    raise
finally:
    result['elapsed'] = round(time.monotonic() - started, 3)
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)
