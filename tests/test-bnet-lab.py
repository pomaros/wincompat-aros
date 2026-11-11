#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Host controls: a lab shutdown must never signal an unrelated process."""
import importlib.util
from pathlib import Path
import tempfile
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


if __name__ == '__main__':
    unittest.main()
