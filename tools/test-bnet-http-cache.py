#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Host cache protocol and publication checks, without external requests."""
import hashlib
import concurrent.futures
import http.client
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import threading
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("cache", Path(__file__).with_name("bnet-http-cache.py"))
cache = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cache)
URL = "https://us.cdn.blizzard.com/tpr/bnt002/data/ab/cd/" + "abcd" * 8


class Response(io.BytesIO):
    def __init__(self, body, status=200, headers=None):
        super().__init__(body)
        self.status = status
        self.headers = {"Content-Length": str(len(body)), **(headers or {})}


class Tests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.store = cache.Cache(self.tmp.name)

    def test_fetch_resume_and_complete_publication(self):
        class Interrupted(Response):
            def read(self, n=-1):
                if self.tell():
                    raise OSError("connection interrupted")
                return super().read(3)
        first = Interrupted(b"abcdef", headers={"ETag": '"origin"'})
        second = Response(b"def", 206, {"Content-Range": "bytes 3-5/6", "ETag": '"origin"'})
        requests = []
        def fetch(request, **_):
            requests.append(request)
            if len(requests) == 2:
                self.assertFalse(self.store.paths(URL)[0].exists())
            return first if len(requests) == 1 else second
        with patch.object(cache.urllib.request, "urlopen", fetch), patch.object(cache.time, "sleep"):
            data, meta, hit = self.store.get(URL)
        self.assertFalse(hit)
        self.assertEqual(data.read_bytes(), b"abcdef")
        self.assertEqual(meta["sha256"], hashlib.sha256(b"abcdef").hexdigest())
        self.assertEqual(requests[1].get_header("Range"), "bytes=3-")
        self.assertEqual(requests[1].get_header("If-range"), '"origin"')
        with patch.object(cache.urllib.request, "urlopen", side_effect=AssertionError("cache hit fetched upstream")):
            self.assertTrue(self.store.get(URL)[2])

    def test_failure_never_publishes_partial_object(self):
        with patch.object(cache.urllib.request, "urlopen", side_effect=OSError("offline")), patch.object(cache.time, "sleep"):
            with self.assertRaises(OSError):
                self.store.get(URL)
        data, receipt, _ = self.store.paths(URL)
        self.assertFalse(data.exists())
        self.assertFalse(receipt.exists())

    def test_independent_cache_instances_share_one_download(self):
        other = cache.Cache(self.tmp.name)
        with patch.object(cache.urllib.request, "urlopen", return_value=Response(b"shared")) as upstream:
            with concurrent.futures.ThreadPoolExecutor(2) as workers:
                futures = [workers.submit(store.get, URL) for store in (self.store, other)]
                results = [f.result(timeout=3) for f in futures]
        self.assertEqual(upstream.call_count, 1)
        self.assertEqual(sorted(result[2] for result in results), [False, True])
        self.assertTrue(all(result[0].read_bytes() == b"shared" for result in results))

    def test_http_ranges_and_head(self):
        body = bytes(range(256)) * 40
        with patch.object(cache.urllib.request, "urlopen", return_value=Response(body)):
            self.store.get(URL)
        server = cache.http.server.ThreadingHTTPServer(("127.0.0.1", 0), cache.Handler)
        server.cache = self.store
        worker = threading.Thread(target=server.serve_forever)
        worker.start()
        try:
            def request(method="GET", extra=None, host="us.cdn.blizzard.com"):
                c = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=3)
                c.request(method, cache.urllib.parse.urlsplit(URL).path,
                          headers={"Host": host, **(extra or {})})
                r = c.getresponse(); result = r.status, dict(r.headers), r.read(); c.close()
                return result
            with patch.object(cache.urllib.request, "urlopen", side_effect=AssertionError("unexpected upstream fetch")):
                status, headers, content = request()
                self.assertEqual((status, content), (200, body))
                self.assertEqual(headers["X-AROS-Cache"], "HIT")
                status, headers, content = request(extra={"Range": "bytes=250-270"})
                self.assertEqual((status, content), (206, body[250:271]))
                self.assertEqual(headers["Content-Range"], "bytes 250-270/10240")
                self.assertEqual(request(extra={"Range": "bytes=-13"})[2], body[-13:])
                self.assertEqual(request(extra={"Range": "bytes=999999-"})[0], 416)
                status, headers, content = request("HEAD")
                self.assertEqual((status, content, headers["Content-Length"]), (200, b"", str(len(body))))
                self.assertEqual(request(extra={"Range": "bytes=2-3", "If-Range": '"wrong"'})[2], body)
                self.assertEqual(request(host="example.com")[0], 400)
        finally:
            server.shutdown(); worker.join(); server.server_close()


if __name__ == "__main__":
    unittest.main()
