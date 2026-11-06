<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Local Blizzard download cache

The host-side [HTTP cache](../tools/bnet-http-cache.py) makes repeated installer
diagnostics independent of repeated CDN transfers. It stores complete immutable
Blizzard `/tpr/.../data/...` and `/tpr/.../config/...` objects on the Mac. Each
object has a receipt with its URL, size and SHA256. The original application
continues to validate its own manifests and signatures.

Run from the wincompat-aros checkout:

```sh
python3 tools/bnet-http-cache.py --cache ../Build/bnet-cdn-cache --jobs 2 prefetch \
  --log ../Build/w-linux-launch/cleanwrite-bc.log
python3 tools/bnet-http-cache.py --cache ../Build/bnet-cdn-cache verify
python3 tools/bnet-http-cache.py --cache ../Build/bnet-cdn-cache serve --port 18864
```

`prefetch` accepts explicit URLs and repeated `--log` inputs. It ignores URLs
outside the immutable CDN path format. Completed objects survive process/VM
restarts; partial downloads are never served as complete files. Concurrent
prefetch/server processes coordinate through per-object file locks. Failed
transfers retry using byte ranges, and a server ignoring a range causes a full
replacement download. The server binds only host loopback.

Build LinuxHost with `tools/build-linux-host.sh`, transfer it through the owned
guest control transport, and launch the installer with:

```text
LinuxHost --no-profile --http-forward 10.0.2.2:18864 \
  --env WINEPREFIX=/home/aros/.wine -- /usr/bin/wine /home/aros/Battle.net-Setup.exe
```

The option explicitly forwards non-loopback IPv4 TCP connections destined for
port80 to the cache. QEMU user networking exposes the host loopback server as
`10.0.2.2`. HTTP Host headers preserve the requested origin. TLS connections
and the Agent's local IPC keep their normal paths. The cache accepts Blizzard
hosts only. Public discovery/version requests bypass storage and are fetched
live over HTTPS. It is a diagnostic download route, not a general HTTP proxy.

The installer must be relaunched with this option; an existing controller's
connections are not changed. On a cold miss the cache first downloads and
verifies the response length, then serves it; prefetch large objects before
launch to avoid application timeouts. Hostname is part of the key, so alternate
CDN hosts can require separate downloads. Internet access is still needed for
discovery, uncached content, and login.

GET and HEAD support complete objects, single byte ranges, suffix ranges,
If-Range, Content-Range and416 responses. `events.jsonl` records fetches, cache
hits and served byte ranges without request headers. `verify` rereads every
completed object and checks its receipt. Host protocol tests run with:

```sh
python3 tools/test-bnet-http-cache.py
```

For guest validation, request a known CDN byte range through the forwarded
LinuxHost and compare its byte count/hash to the direct-download reference.
Require a cache `serve` event with `hit: true` and guest exit0. This validates
the cache route and byte-range handling; it is separate from installer success.
