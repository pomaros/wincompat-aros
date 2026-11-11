#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Host controls: a lab shutdown must never signal an unrelated process."""
import importlib.util
from pathlib import Path
import tempfile
import socket
import threading
import time
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location('bnet_lab', Path(__file__).parents[1] / 'tools/bnet-lab.py')
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)


class Ownership(unittest.TestCase):
    def test_invalid_pid_never_reaches_os(self):
        with patch.object(lab.subprocess, 'run') as run, patch.object(lab.os, 'kill') as kill:
            for pid in [None, -1, 0, 1, '123', True]:
                self.assertFalse(lab.stop_owned(pid, 'qemu'))
            run.assert_not_called()
            kill.assert_not_called()

    def test_other_vm_and_reused_pid_are_preserved(self):
        with patch.object(lab.os, 'kill') as kill:
            for command in ['sleep 1000', 'qemu-system-aarch64 -qmp unix:/other/qmp.sock,server=on']:
                with patch.object(lab, 'process_command', return_value=command):
                    self.assertFalse(lab.stop_owned(1234, 'qemu'))
            kill.assert_not_called()

    def test_owned_vm_only(self):
        command = f'qemu-system-aarch64 -qmp unix:{lab.PROFILE}/qmp.sock,server=on,wait=off'
        with patch.object(lab, 'process_command', return_value=command), patch.object(lab.os, 'kill') as kill:
            self.assertTrue(lab.stop_owned(1234, 'qemu'))
            kill.assert_called_once_with(1234, lab.signal.SIGTERM)

    def test_other_control_server_is_preserved(self):
        command = f'python3 {lab.CONTROL} --out /other/control serve'
        with patch.object(lab, 'process_command', return_value=command), patch.object(lab.os, 'kill') as kill:
            self.assertFalse(lab.stop_owned(1234, 'control', {'control': '/ours/control/control.sock'}))
            kill.assert_not_called()

    def test_missing_state_does_not_signal(self):
        with patch.object(lab, 'state', return_value={}), patch.object(lab, 'alive', return_value=None), \
             patch.object(lab.os, 'kill') as kill:
            lab.down()
            kill.assert_not_called()

    def test_failed_flush_keeps_vm(self):
        with patch.object(lab, 'state', return_value={}), patch.object(lab, 'alive', return_value=1234), \
             patch.object(lab, 'put_text', side_effect=SystemExit('flush failed')), \
             patch.object(lab, 'qmp') as qmp, patch.object(lab.os, 'kill') as kill:
            with self.assertRaisesRegex(SystemExit, 'VM retained'):
                lab.down()
            qmp.assert_not_called()
            kill.assert_not_called()

    def test_profile_lock_refuses_before_mutation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'runtime').mkdir()
            (root / 'runtime/System.img').touch()
            with open(root / 'profile.lock', 'a+b') as lock:
                lab.fcntl.flock(lock, lab.fcntl.LOCK_EX | lab.fcntl.LOCK_NB)
                with patch.object(lab, 'PROFILE', root), patch.object(lab, 'VOLUME', root), \
                     patch.object(lab, 'ensure_qt') as mutate:
                    with self.assertRaisesRegex(SystemExit, 'locked'):
                        lab.up(60)
                    mutate.assert_not_called()


class SessionMode(unittest.TestCase):
    def test_guest_error_is_retained_when_stderr_is_empty(self):
        from subprocess import CompletedProcess
        reply = CompletedProcess([], 1, '{"result":"ERROR","error":"guest file unavailable"}', '')
        with patch.object(lab, 'state', return_value={'control': '/tmp/test.sock'}), \
             patch.object(lab.subprocess, 'run', return_value=reply):
            with self.assertRaises(lab.ControlError) as caught:
                lab.control('get', 'VMWORK0:missing', '/tmp/missing')
            self.assertEqual(caught.exception.response['error'], 'guest file unavailable')
            self.assertIn('guest file unavailable', str(caught.exception))

    def test_named_controller_keeps_served_configuration(self):
        with tempfile.TemporaryDirectory() as tmp:
            with patch.object(lab, 'LAB', Path(tmp)), patch.object(lab, 'save') as save, \
                 patch.object(lab, 'control'), patch.object(lab, 'journal'), \
                 patch.object(lab, 'put_text') as put:
                lab.session('mode-test', 'LinuxHost-candidate')
                script, destination = put.call_args.args
                self.assertEqual(destination, 'VMWORK0:mode-test.script')
                self.assertIn('LinuxHost-candidate --no-audit --smp --served --native-io ', script)
                self.assertEqual(save.call_args.kwargs['expected_mode'],
                                 {'served': 1, 'smp': 1, 'native_io': 1, 'audit': 0})


class DevTools(unittest.TestCase):
    def test_notifications_do_not_extend_deadline(self):
        client, server = socket.socketpair()
        stopped = threading.Event()
        def peer():
            try:
                server.recv(4096)
                server.sendall(b'HTTP/1.1 101 Switching Protocols\r\n\r\n')
                while not stopped.wait(0.005):
                    payload = b'{"method":"notification"}'
                    server.sendall(bytes([0x81, len(payload)]) + payload)
            except OSError:
                pass
            finally:
                server.close()
        thread = threading.Thread(target=peer)
        thread.start()
        before = time.monotonic()
        try:
            with patch.object(lab.socket, 'create_connection', return_value=client):
                with self.assertRaises(TimeoutError):
                    lab.cdp('Runtime.evaluate', {}, timeout=0.15,
                            target={'webSocketDebuggerUrl': 'ws://localhost/devtools/page/test'})
            self.assertLess(time.monotonic() - before, 1)
            self.assertEqual(client.fileno(), -1)
        finally:
            stopped.set()
            client.close()
            thread.join(1)

    def test_refused_handshake_closes_socket(self):
        client, server = socket.socketpair()
        server.sendall(b'HTTP/1.1 503 Busy\r\n\r\n')
        try:
            with patch.object(lab.socket, 'create_connection', return_value=client):
                with self.assertRaisesRegex(RuntimeError, 'handshake refused'):
                    lab.cdp('Runtime.evaluate', {}, timeout=1,
                            target={'webSocketDebuggerUrl': 'ws://localhost/devtools/page/test'})
            self.assertEqual(client.fileno(), -1)
        finally:
            client.close()
            server.close()


if __name__ == '__main__':
    unittest.main()
