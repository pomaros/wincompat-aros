#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Passively sample framebuffer pixels and the controller's display frame ring.

No input or JavaScript is injected. Pixel changes are not FPS for static content.
Use the center rectangle to observe the native loading spinner during startup.
"""
import argparse, hashlib, importlib.util, json, re, shutil, struct, time
from pathlib import Path

spec = importlib.util.spec_from_file_location('lab', Path(__file__).with_name('bnet-lab.py'))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--seconds', type=int, default=180)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--rect', default='464,336,96,96')
a = p.parse_args()
rect = tuple(map(int, a.rect.split(',')))
if not 1 <= a.seconds <= 600 or len(rect) != 4 or min(rect) < 0 or not rect[2] or not rect[3]:
    p.error('invalid duration or rectangle')
state = lab.state()
for key in ('deadline', 'runner_deadline', 'client_deadline'):
    if state.get(key, 0) < time.time() + a.seconds + 30:
        p.error(key + ' does not cover capture')
out = a.out.expanduser().resolve()
out.mkdir(parents=True, mode=0o700, exist_ok=False)
shutil.copy2(__file__, out / 'capture-source.py')
(out / 'session-state.json').write_text(json.dumps(state, indent=2))
started = time.monotonic()
result = {'state': 'RUNNING', 'scope': __doc__, 'rectangle': rect}
native = None
last_sequence = 0
last_hash = None
last_change = None
max_unchanged = 0
changes = 0
next_native = 0
snapshots = 0
try:
    with (out / 'pixels.jsonl').open('w') as pixels_log, (out / 'frames.jsonl').open('w') as frames_log:
        while time.monotonic() - started < a.seconds:
            tick = time.monotonic()
            elapsed = tick - started
            if elapsed >= next_native:
                if lab.state().get('session') != state['session'] or not lab.alive('qemu.pid'):
                    raise RuntimeError('VM/session ended or changed')
                if native is None:
                    serial = (lab.PROFILE / 'runtime/serial.log').read_text(errors='replace')
                    serial = serial.rsplit('[LX] run text main ', 1)[-1]
                    match = re.search(r'\[LX\] display frames=((?:0x)?[0-9a-fA-F]+) slots=(\d+) stride=(\d+)', serial)
                    if match:
                        address, slots, stride = int(match[1], 16), int(match[2]), int(match[3])
                        if stride != 96 or not 1 <= slots <= 4096:
                            raise RuntimeError('unsupported frame ring layout')
                        native = (address, slots, stride)
                        result['native_ring'] = native
                        version = re.search(r'version=(\d+)', serial[match.start():].splitlines()[0])
                        result['native_ring_version'] = int(version[1]) if version else 1
                next_native = elapsed + 1
                if native:
                    dump = out / 'ring.bin'
                    reply = lab.qmp({'execute': 'memsave', 'arguments': {
                        'val': native[0], 'size': native[1] * native[2], 'filename': str(dump)}})
                    if 'error' in reply[0]:
                        raise RuntimeError('native frame snapshot refused: ' + str(reply[0]))
                    raw = dump.read_bytes()
                    if len(raw) != native[1] * native[2]:
                        raise RuntimeError('short native ring snapshot')
                    records = []
                    for offset in range(0, len(raw), native[2]):
                        row = struct.unpack_from('<12Q', raw, offset)
                        if row[0] and row[0] == row[-1] and row[0] > last_sequence:
                            records.append(row)
                    for row in sorted(records):
                        record = dict(zip(('sequence', 'received_us', 'finished_us', 'gap_us', 'pid', 'hwnd',
                                           'width', 'height', 'bytes', 'drawn', 'reserved', 'end_sequence'), row))
                        record['observed_elapsed'] = elapsed
                        record['handler_wait_us'] = record.pop('reserved') if result['native_ring_version'] == 2 else None
                        frames_log.write(json.dumps(record) + '\n')
                        if last_sequence and row[0] != last_sequence + 1:
                            result['missed_native_records'] = result.get('missed_native_records', 0) + row[0] - last_sequence - 1
                        last_sequence = row[0]
                    frames_log.flush()
            ppm = out / 'current.ppm'
            reply = lab.qmp({'execute': 'screendump', 'arguments': {'filename': str(ppm)}})
            if 'error' in reply[0]:
                raise RuntimeError('framebuffer snapshot refused')
            raw = ppm.read_bytes()
            header = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', raw)
            if not header:
                raise RuntimeError('unsupported framebuffer format')
            width, height = map(int, header.groups())
            x, y, w, h = rect
            data = raw[header.end():]
            if x+w > width or y+h > height or len(data) != width*height*3:
                raise RuntimeError('invalid framebuffer dimensions')
            crop = b''.join(data[((y+i)*width+x)*3:((y+i)*width+x+w)*3] for i in range(h))
            digest = hashlib.sha256(crop).hexdigest()
            blue = sum(r < 60 and g > 70 and b > 150 for r, g, b in zip(crop[0::3], crop[1::3], crop[2::3]))
            changed = digest != last_hash
            if changed:
                if last_change is not None:
                    max_unchanged = max(max_unchanged, elapsed-last_change)
                last_change = elapsed
                last_hash = digest
                changes += 1
                if snapshots < 64:
                    (out / f'crop-{snapshots:03d}.ppm').write_bytes(f'P6\n{w} {h}\n255\n'.encode()+crop)
                    snapshots += 1
            pixels_log.write(json.dumps({'elapsed': elapsed, 'sha256': digest, 'changed': changed,
                                        'blue_pixels': blue, 'capture_seconds': time.monotonic()-tick})+'\n')
            pixels_log.flush()
            result.update(elapsed=elapsed, pixel_changes=changes,
                          max_unchanged_seconds=max(max_unchanged, elapsed-last_change if last_change is not None else elapsed),
                          last_native_sequence=last_sequence)
            (out / 'result.json').write_text(json.dumps(result, indent=2))
            time.sleep(max(0, min(.1-(time.monotonic()-tick), a.seconds-(time.monotonic()-started))))
        result['state'] = 'CAPTURE_COMPLETED'
except BaseException as error:
    result.update(state='CAPTURE_FAILED', error=repr(error))
    raise
finally:
    result['elapsed'] = time.monotonic()-started
    (out / 'result.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result), flush=True)
