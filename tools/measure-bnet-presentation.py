#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Measure visible animation updates in QEMU, not just JavaScript callbacks.

A temporary 24-pixel square encodes its animation sequence in RGB. QMP reads
the actual framebuffer. The observed update rate is a lower bound, limited by
capture speed; it is a small animation test, not whole-page or game FPS.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import time
import urllib.request

spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--seconds', type=int, default=8, choices=range(2, 21))
parser.add_argument('--url', help='unique target URL substring; default is the first page')
parser.add_argument('--input-motion', action='store_true',
                    help='diagnostic: wake native input with pointer motion before each capture')
args = parser.parse_args()
target = None
if args.url:
    with urllib.request.urlopen('http://127.0.0.1:19224/json/list', timeout=5) as f:
        matches = [t for t in json.load(f) if args.url in t.get('url', '') and t.get('webSocketDebuggerUrl')]
    if len(matches) != 1:
        parser.error('URL must select exactly one live target')
    target = matches[0]
out = lab.rundir() / ('presentation-' + str(time.time_ns()))
out.mkdir()
ppm = out / 'sample.ppm'
expression = '''(()=>{
 if(window.__labPresent)window.__labPresent.stop();
 const box=document.createElement('div');
 box.style.cssText='position:fixed;left:24px;top:160px;width:24px;height:24px;box-sizing:border-box;border:4px solid rgb(213,17,197);z-index:2147483647;pointer-events:none;contain:strict';
 document.body.appendChild(box);
 let frame,timer,n=0;const p=window.__labPresent={};
 p.stop=()=>{cancelAnimationFrame(frame);clearTimeout(timer);box.remove()};
 const tick=()=>{n++;p.sequence=n;box.style.backgroundColor=`rgb(${n&255},${(n>>8)&255},127)`;frame=requestAnimationFrame(tick)};
 tick();timer=setTimeout(p.stop,TTL);
 return {width:innerWidth,height:innerHeight,ratio:devicePixelRatio};
})()'''.replace('TTL', str((args.seconds + 10) * 1000))
rows = []
result = {'scope': __doc__, 'state': 'RUNNING', 'target_url': target.get('url') if target else 'first page'}
result['diagnostic_input_motion'] = args.input_motion
try:
    result['viewport'] = lab.evaluate(expression, timeout=5, target=target)
    started = time.monotonic()
    marker = None
    while time.monotonic() - started < args.seconds:
        before = time.monotonic()
        commands = []
        if args.input_motion:
            # The empty friends-panel area avoids controls and the marker.
            # No button/key event is sent. This intervention is not acceptance.
            commands.append({'execute': 'input-send-event', 'arguments': {'events': [
                {'type': 'abs', 'data': {'axis': 'x', 'value': (900 + len(rows) % 2) * 32767 // 1023}},
                {'type': 'abs', 'data': {'axis': 'y', 'value': 150 * 32767 // 767}}]}})
        commands.append({'execute': 'screendump', 'arguments': {'filename': str(ppm)}})
        lab.qmp(*commands)
        raw = ppm.read_bytes()
        header = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', raw)
        if not header:
            raise RuntimeError('unsupported QMP PPM format')
        width, height = map(int, header.groups())
        pixels = raw[header.end():]
        if len(pixels) != width * height * 3:
            raise RuntimeError('incomplete framebuffer capture')
        if marker is None:
            index = pixels.find(bytes((213, 17, 197)) * 8)
            if index >= 0 and index % 3 == 0:
                marker = index + (8 * width + 8) * 3
                result['marker_xy'] = [index // 3 % width, index // 3 // width]
                (out / 'first.ppm').write_bytes(raw)
        color = pixels[marker:marker + 3] if marker is not None else b''
        seq = color[0] + (color[1] << 8) if len(color) == 3 and color[2] == 127 else None
        rows.append({'seconds': time.monotonic() - started, 'sequence': seq,
                     'capture_seconds': time.monotonic() - before})
        time.sleep(max(0, 1 / 60 - (time.monotonic() - before)))
    valid = [r for r in rows if r['sequence'] is not None]
    if len(valid) < 2:
        raise RuntimeError('animation marker not observed in framebuffer')
    changes = sum(a['sequence'] != b['sequence'] for a, b in zip(valid, valid[1:]))
    duration = valid[-1]['seconds'] - valid[0]['seconds']
    result.update(state='MEASURED', observed_changes=changes, measured_seconds=duration,
                  observed_updates_per_second=changes / duration,
                  capture_samples=len(rows), missing_marker_samples=len(rows) - len(valid))
    result['javascript_sequence'] = lab.evaluate('window.__labPresent?.sequence', timeout=3, target=target)
except BaseException as e:
    result.update(state='ERROR', error=repr(e))
    raise
finally:
    try:
        lab.evaluate('window.__labPresent?.stop()', timeout=3, target=target)
    except Exception as e:
        result['cleanup_error'] = repr(e)  # guest timer also bounds the overlay
    (out / 'samples.json').write_text(json.dumps(rows, indent=2) + '\n')
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({'directory': str(out), **result}, indent=2))
