#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Local immutable Blizzard CDN cache for repeatable installer diagnostics."""
import argparse
import concurrent.futures
import fcntl
import hashlib
import http.client
import http.server
import json
import os
from pathlib import Path
import re
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

IMMUTABLE = re.compile(r"^/tpr/[A-Za-z0-9_-]+/(?:data|config)/[0-9a-f]{2}/[0-9a-f]{2}/[0-9a-f]{32}(?:\.index)?$")


def canonical(url, immutable=True):
    u = urllib.parse.urlsplit(url)
    host = (u.hostname or "").lower()
    if u.scheme not in ("http", "https") or u.username or u.password or u.port not in (None, 80, 443):
        raise ValueError("unsupported CDN URL")
    if not any(host.endswith("." + d) or host == d for d in ("blizzard.com", "battle.net")):
        raise ValueError("only Blizzard hosts are accepted")
    if immutable and (u.query or u.fragment or not IMMUTABLE.fullmatch(u.path)):
        raise ValueError("only immutable CDN data/config objects are cached")
    # CDN paths include content identifiers; retain the hostname in the key so
    # different origins cannot silently substitute for each other.
    return urllib.parse.urlunsplit(("https", host, u.path, u.query, ""))


def byte_range(value, size):
    if value is None:
        return 0, size
    match = re.fullmatch(r"bytes=(\d*)-(\d*)", value.strip())
    if not match or not any(match.groups()) or size == 0:
        raise ValueError("unsatisfiable range")
    start, end = match.groups()
    if not start:
        length = int(end)
        if not length:
            raise ValueError("empty suffix")
        return max(0, size - length), size
    start = int(start)
    end = min(size, int(end) + 1) if end else size
    if start >= size or start >= end:
        raise ValueError("unsatisfiable range")
    return start, end


class Cache:
    def __init__(self, directory, jobs=2):
        self.root = Path(directory)
        self.root.mkdir(parents=True, exist_ok=True)
        self.guard = threading.Lock()
        self.locks = {}
        self.slots = threading.Semaphore(jobs)
        self.events = self.root / "events.jsonl"

    def event(self, **fields):
        fields["time"] = time.time()
        with self.guard, self.events.open("a") as out:
            out.write(json.dumps(fields, sort_keys=True) + "\n")

    def paths(self, url):
        key = hashlib.sha256(url.encode()).hexdigest()
        return self.root / (key + ".data"), self.root / (key + ".json"), self.root / (key + ".part")

    def get(self, url):
        url = canonical(url)
        with self.guard:
            lock = self.locks.setdefault(url, threading.Lock())
        key = hashlib.sha256(url.encode()).hexdigest()
        with lock, (self.root / (key + ".lock")).open("a") as file_lock:
            fcntl.flock(file_lock, fcntl.LOCK_EX)
            data, receipt, partial = self.paths(url)
            if data.exists() and receipt.exists():
                meta = json.loads(receipt.read_text())
                if data.stat().st_size == meta["size"]:
                    return data, meta, True
            with self.slots:
                self.event(event="fetch", url=url)
                # Only publish complete responses. Resume a partial transfer
                # with If-Range so a changed object cannot mix representations.
                etag = None
                for attempt in range(4):
                    offset = partial.stat().st_size if partial.exists() else 0
                    headers = {"Accept-Encoding": "identity", "User-Agent": "AROS-CDN-cache/1"}
                    if offset:
                        headers["Range"] = f"bytes={offset}-"
                        if etag:
                            headers["If-Range"] = etag
                    try:
                        request = urllib.request.Request(url, headers=headers)
                        with urllib.request.urlopen(request, timeout=45) as response:
                            if response.status == 206:
                                content_range = re.fullmatch(r"bytes (\d+)-(\d+)/(\d+)", response.headers.get("Content-Range", ""))
                                if not content_range or int(content_range[1]) != offset:
                                    raise ValueError("invalid upstream partial response")
                                total = int(content_range[3])
                            elif response.status == 200:
                                offset = 0
                                total = int(response.headers["Content-Length"])
                            else:
                                raise ValueError(f"unexpected upstream status {response.status}")
                            if response.headers.get("Content-Encoding", "identity") != "identity":
                                raise ValueError("encoded upstream response")
                            etag = response.headers.get("ETag") or response.headers.get("Last-Modified")
                            with partial.open("ab" if offset else "wb") as out:
                                while chunk := response.read(1024 * 1024):
                                    out.write(chunk)
                                out.flush()
                                os.fsync(out.fileno())
                            if partial.stat().st_size != total:
                                raise OSError("incomplete upstream body")
                            with partial.open("rb") as src:
                                digest = hashlib.file_digest(src, "sha256").hexdigest()
                            meta = {"url": url, "size": total, "sha256": digest,
                                    "content_type": response.headers.get("Content-Type", "application/octet-stream"),
                                    "last_modified": response.headers.get("Last-Modified"), "fetched_at": time.time()}
                            partial.replace(data)
                            temporary = receipt.with_suffix(".json.tmp")
                            temporary.write_text(json.dumps(meta, indent=2) + "\n")
                            temporary.replace(receipt)
                            self.event(event="stored", url=url, size=total, sha256=digest)
                            return data, meta, False
                    except (OSError, ValueError, http.client.HTTPException, urllib.error.URLError) as error:
                        self.event(event="retry", url=url, attempt=attempt + 1, error=str(error))
                        if attempt == 3:
                            raise
                        time.sleep(min(2 ** attempt, 4))


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *_):
        pass

    def do_HEAD(self):
        self.serve(head=True)

    def do_GET(self):
        self.serve(head=False)

    def serve(self, head):
        cache = self.server.cache
        try:
            url = self.path if self.path.startswith(("http://", "https://")) else "https://" + self.headers.get("Host", "") + self.path
            url = canonical(url, immutable=False)
            parsed = urllib.parse.urlsplit(url)
            if parsed.query or not IMMUTABLE.fullmatch(parsed.path):
                # Version/discovery responses remain live, never a replay of
                # stale metadata or an authenticated application response.
                request = urllib.request.Request(url, method="HEAD" if head else "GET",
                                                 headers={"Accept-Encoding": "identity"})
                try:
                    response = urllib.request.urlopen(request, timeout=45)
                except urllib.error.HTTPError as error:
                    response = error
                with response:
                    body = b"" if head else response.read(4 * 1024 * 1024 + 1)
                    if len(body) > 4 * 1024 * 1024:
                        raise ValueError("discovery response too large")
                    self.send_response(response.status)
                    self.send_header("Content-Type", response.headers.get("Content-Type", "application/octet-stream"))
                    self.send_header("Content-Length", response.headers.get("Content-Length", "0") if head else str(len(body)))
                    self.send_header("X-AROS-Cache", "BYPASS")
                    self.end_headers()
                    if not head:
                        self.wfile.write(body)
                return
            data, meta, hit = cache.get(url)
            size = meta["size"]
            tag = '"' + meta["sha256"] + '"'
            requested_range = self.headers.get("Range")
            if self.headers.get("If-Range") not in (None, tag, meta.get("last_modified")):
                requested_range = None
            try:
                start, end = byte_range(requested_range, size)
            except ValueError:
                self.send_response(416)
                self.send_header("Content-Range", f"bytes */{size}")
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            self.send_response(206 if requested_range else 200)
            self.send_header("Content-Type", meta["content_type"])
            self.send_header("Content-Length", str(end - start))
            self.send_header("Accept-Ranges", "bytes")
            self.send_header("ETag", tag)
            self.send_header("X-AROS-Cache", "HIT" if hit else "MISS")
            if meta.get("last_modified"):
                self.send_header("Last-Modified", meta["last_modified"])
            if requested_range:
                self.send_header("Content-Range", f"bytes {start}-{end - 1}/{size}")
            self.end_headers()
            if not head:
                with data.open("rb") as src:
                    src.seek(start)
                    remaining = end - start
                    while remaining:
                        chunk = src.read(min(remaining, 1024 * 1024))
                        if not chunk:
                            raise OSError("cached body truncated")
                        self.wfile.write(chunk)
                        remaining -= len(chunk)
            cache.event(event="serve", url=url, hit=hit, start=start, end=end, head=head)
        except (BrokenPipeError, ConnectionResetError):
            self.close_connection = True
        except ValueError as error:
            self.send_error(400, str(error))
        except Exception as error:
            cache.event(event="error", error=str(error))
            self.send_error(502, "upstream object unavailable")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=2)
    sub = parser.add_subparsers(dest="command", required=True)
    serve = sub.add_parser("serve")
    serve.add_argument("--port", type=int, default=18864)
    prefetch = sub.add_parser("prefetch")
    prefetch.add_argument("urls", nargs="*")
    prefetch.add_argument("--log", type=Path, action="append", default=[])
    sub.add_parser("verify")
    args = parser.parse_args()
    if not 1 <= args.jobs <= 16:
        parser.error("--jobs must be between 1 and 16")
    cache = Cache(args.cache, args.jobs)
    if args.command == "serve":
        server = http.server.ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
        server.cache = cache
        print(f"READY http://127.0.0.1:{server.server_port} cache={cache.root}", flush=True)
        server.serve_forever()
    elif args.command == "verify":
        count = total = 0
        for receipt in cache.root.glob("*.json"):
            meta = json.loads(receipt.read_text())
            data = receipt.with_suffix(".data")
            with data.open("rb") as src:
                digest = hashlib.file_digest(src, "sha256").hexdigest()
            if digest != meta["sha256"] or data.stat().st_size != meta["size"]:
                raise SystemExit(f"cache verification failed: {data.name}")
            count += 1
            total += meta["size"]
        print(json.dumps({"verified_objects": count, "bytes": total}))
    else:
        urls = set(args.urls)
        for log in args.log:
            urls.update(re.findall(r"https?://[^\s'\"<>]+", log.read_text(errors="replace")))
        clean = set()
        for url in urls:
            try:
                clean.add(canonical(url))
            except ValueError:
                pass
        failed = 0
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            futures = {pool.submit(cache.get, u): u for u in sorted(clean)}
            for future in concurrent.futures.as_completed(futures):
                url = futures[future]
                try:
                    _, meta, hit = future.result()
                    print(json.dumps({"url": url, "bytes": meta["size"], "hit": hit}), flush=True)
                except Exception as error:
                    failed += 1
                    print(json.dumps({"url": url, "error": str(error)}), flush=True)
        raise SystemExit(bool(failed))


if __name__ == "__main__":
    main()
