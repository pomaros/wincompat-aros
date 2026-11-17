#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("measure", Path(__file__).resolve().parents[1] /
                                              "tools/measure-bnet-login.py")
measure = importlib.util.module_from_spec(spec)
spec.loader.exec_module(measure)


class LoginMeasurement(unittest.TestCase):
    def test_refuses_an_existing_session_before_dispatch(self):
        with patch.object(measure, "targets", return_value=[]), patch.object(measure.subprocess, "run") as run:
            with self.assertRaises(ValueError):
                measure.measure(24000, 10, ["submit"])
            run.assert_not_called()

    def test_checks_the_login_document_even_if_the_first_page_is_unrelated(self):
        page = {"type": "page", "id": "login", "title": "Login", "url": "https://example.test/login",
                "webSocketDebuggerUrl": "ws://localhost/devtools/page/login"}
        other = dict(page, id="other", title="Background")
        snapshots = [OSError(), [other, page], [page, other]]
        replies = [{"result": {"result": {"value": ready}}} for ready in (None, "submit")]
        with patch.object(measure, "targets", side_effect=snapshots), patch.object(measure.subprocess, "run"), \
             patch.object(measure.time, "sleep"), patch.object(measure.lab, "cdp", side_effect=replies) as evaluate:
            result = measure.measure(24000, 10, ["submit"])
        self.assertEqual(result["result"], "PASS")
        self.assertEqual(result["target"], "login")
        self.assertEqual([call.kwargs["target"] for call in evaluate.call_args_list], [page, page])
        self.assertTrue(all(call.kwargs["port"] == 24000 for call in evaluate.call_args_list))


if __name__ == "__main__":
    unittest.main()
