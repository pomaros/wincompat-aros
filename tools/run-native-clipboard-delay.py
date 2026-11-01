#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Observe a real posted clipboard reader independently before AbortIO/rescue."""
import argparse
import fcntl
import hashlib
import json
import re
import socket
import os
import signal
import subprocess
import time
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
p = argparse.ArgumentParser(description=__doc__)
for name in ('probe', 'resources', 'device', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--device-receipt', type=Path)
p.add_argument('--expect-abort', action='store_true')
p.add_argument('--worker', action='store_true', help='Observe two asynchronous worker waiters and their independent cancellation')
a = p.parse_args()
binary = 'clipboard-worker-probe' if a.worker else 'clipboard-delay-probe'
probe, resources, device, out = (getattr(a, n).resolve() for n in ('probe', 'resources', 'device', 'out'))
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
evidence = json.loads((probe / 'result.json').read_text())
assert evidence['result'] == 'NATIVE_COMPILED_NOT_EXECUTED'
assert sha(probe / binary) == evidence['binary_sha256']
for name, digest in evidence['inputs'].items():assert sha(Path(name)) == digest, name
if a.device_receipt:
    candidate = json.loads(a.device_receipt.read_text())
    assert candidate['binary_sha256'] == sha(device)
    for name, digest in candidate['inputs'].items():assert sha(Path(name)) == digest, name
else:
    assert evidence['inputs'][str(device)] == sha(device)
package = resources.parent / 'result.json'
assert json.loads(package.read_text())['source_revision'] == evidence['source_commit']
inputs = {str(f): sha(f) for f in (probe / 'result.json', package, device, resources / 'System.img', resources / 'edk2-aarch64-code.fd')}
if a.device_receipt:inputs[str(a.device_receipt.resolve())] = sha(a.device_receipt)
class RSP:
    def __init__(self, stream):self.s = stream
    def recv(self):
        def byte():
            c = self.s.recv(1)
            if not c:raise EOFError('RSP disconnected')
            return c
        while byte() != b'$':pass
        data = b''
        while True:
            c = byte()
            if c == b'#':break
            data += c
        checksum = byte() + byte()
        assert int(checksum, 16) == sum(data) % 256
        self.s.sendall(b'+')
        return data.decode()
    def send(self, value):
        b = value.encode();self.s.sendall(b'$' + b + b'#' + f'{sum(b)%256:02x}'.encode())
    def cmd(self, value):self.send(value);return self.recv()
    def stop(self):self.s.sendall(b'\x03');return self.recv()
    def memory(self, pointer, length):
        raw = self.cmd(f'm{pointer:x},{length:x}')
        assert not raw.startswith('E'), raw
        data = bytes.fromhex(raw);assert len(data) == length
        return data
    def reg(self, number):return int.from_bytes(bytes.fromhex(self.cmd('p' + format(number, 'x'))), 'little')
    def cores(self):
        cores = []
        for cpu in (1, 2):
            assert self.cmd('Hgp01.' + format(cpu, '02x')) == 'OK'
            cores.append({'cpu': cpu, 'pc': self.reg(32), 'sp': self.reg(31), 'fp': self.reg(29), 'lr': self.reg(30)})
        return cores
    def resume(self):
        assert self.cmd('Hc-1') == 'OK';self.send('vCont;c')
out.mkdir(parents=True, exist_ok=False)
with socket.socket() as reservation:
    reservation.bind(('127.0.0.1', 0));port = reservation.getsockname()[1]
abort = int(a.expect_abort)
if a.worker:assert a.device_receipt, 'worker requires qualified cancellable device'
expected = (r'\[WCLIPWORKER\] PASS export=1 imports=2 early_cancel=1 isolated_cancel=1 stop_read=1 malformed=1 joined=2 resources=0 ticks=[1-9][0-9]*' if a.worker else rf'\[WCLIPDELAY\] PASS abort={abort} rescue={1-abort} joined=1 ports=0 requests=0 devices=0')
cmd = [str(ROOT.parent / 'pomaros-native/tools/qemu-product-check'), str(out / 'runtime'),
       '--image', str(resources / 'System.img'), '--firmware', str(resources / 'edk2-aarch64-code.fd'),
       '--accel', 'tcg', '--cpus', '2', '--timeout', '90', '--gdb', str(port), '--gdb-wait',
       '--file', 'System/C/' + binary + '=' + str(probe / binary),
       '--file', 'System/Devs/clipboard.device=' + str(device),
       '--run', 'VMWORK0:System/C/' + binary + ' VMWork0:System/Devs/clipboard.device' + ('' if a.worker else ' ' + ('abort' if abort else 'noop')),
       '--expect', expected]
(out / 'command.json').write_text(json.dumps(cmd, indent=2) + '\n')
result = {'result': 'FAIL', 'inputs': inputs, 'scope': __doc__, 'expect_abort': bool(abort), 'component_delta': bool(a.device_receipt)}
process = None;rsp = None;stopped = False
with (out / 'profile.lock').open('w') as lock, (out / 'harness.log').open('w') as log:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    try:
        process = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        deadline = time.monotonic() + 100
        while time.monotonic() < deadline:
            if process.poll() is not None:raise RuntimeError('harness stopped before debugger admission')
            try:
                stream = socket.create_connection(('127.0.0.1', port), timeout=0.5);stream.settimeout(10);rsp = RSP(stream);break
            except OSError:time.sleep(0.1)
        assert rsp
        result['rsp_features'] = rsp.cmd('qSupported:multiprocess+')
        result['preflight_stop'] = rsp.cmd('?');stopped = True
        result['preflight_cores'] = rsp.cores()
        rsp.resume();stopped = False
        time.sleep(0.05)
        result['preflight_interrupt'] = rsp.stop();stopped = True
        result['preflight_interrupt_cores'] = rsp.cores()
        rsp.resume();stopped = False
        # This fixture prints addresses only after receiving the real device's
        # posted-read notification. The debugger reads memory independently.
        serial = out / 'runtime/serial.log';matches = []
        prefix = r'\[WCLIPWORKER\] inspect slot=[01] ' if a.worker else r'\[WCLIPDELAY\] inspect '
        pattern = prefix + r'task=(0x[0-9a-f]+) state=(0x[0-9a-f]+) wait=(0x[0-9a-f]+) saved_sp=(0x[0-9a-f]+) reply_task=(0x[0-9a-f]+) request=(0x[0-9a-f]+)'
        expected_waiters = 2 if a.worker else 1
        while time.monotonic() < deadline:
            if process.poll() is not None:raise RuntimeError('harness stopped before posted reader')
            data = serial.read_text(errors='replace') if serial.exists() else ''
            matches = list(re.finditer(pattern, data))
            if len(matches) >= expected_waiters:break
            time.sleep(0.05)
        assert len(matches) == expected_waiters, 'posted reader markers missing'
        result['posted_stop'] = rsp.stop();stopped = True
        observations = []
        for match in matches:
            addresses = dict(zip(('task', 'state', 'wait', 'saved_sp', 'reply_task', 'request'), (int(x, 16) for x in match.groups())))
            observation = {'addresses': addresses, 'cores': rsp.cores()}
            observation['state'] = int.from_bytes(rsp.memory(addresses['state'], 1), 'little')
            observation['wait_mask'] = int.from_bytes(rsp.memory(addresses['wait'], 4), 'little')
            observation['reply_task'] = int.from_bytes(rsp.memory(addresses['reply_task'], 8), 'little')
            observation['saved_sp'] = int.from_bytes(rsp.memory(addresses['saved_sp'], 8), 'little')
            observation['request_bytes'] = rsp.memory(addresses['request'], 64).hex()
            if 0x40000000 <= observation['saved_sp'] < 0x80000000:
                observation['saved_stack'] = rsp.memory(observation['saved_sp'], 256).hex()
            observations.append(observation)
        result['posted_readers'] = observations
        result['posted_reader'] = observations[0]
        (out / 'debugger.json').write_text(json.dumps(result, indent=2) + '\n')
        for observation in observations:
            assert observation['state'] == 4 and observation['wait_mask'] & 16
            assert observation['reply_task'] == observation['addresses']['task']
        assert len({o['addresses']['task'] for o in observations}) == expected_waiters
        rsp.resume();stopped = False;rsp.s.close();rsp = None
        process.wait(timeout=110)
        verdict = json.loads((out / 'runtime/verdict.json').read_text())
        result['runtime_verdict'] = verdict
        assert process.returncode == 0 and verdict['result'] == 'PASS'
        assert all(sha(Path(name)) == digest for name, digest in inputs.items())
        result['result'] = 'NATIVE_CLIPBOARD_WORKER_AROS_QEMU_PASS' if a.worker else ('NATIVE_POSTED_ABORT_PASS' if abort else 'NATIVE_POSTED_ABORT_NOOP_REPRODUCED')
    except Exception as error:
        result['error'] = str(error)
    finally:
        if rsp:
            try:
                if stopped:rsp.resume()
                rsp.s.close()
            except Exception:pass
        if process is not None and process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
            try:process.wait(timeout=15)
            except subprocess.TimeoutExpired:os.killpg(process.pid, signal.SIGKILL);process.wait(timeout=5)
        (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(result['result'], result.get('error', ''))
raise SystemExit(result['result'] == 'FAIL')
