<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows asynchronous socket completion diagnostic

`win-socket-iocp.c` exercises the public Windows socket/completion path used by
event-driven servers. It starts an overlapped AcceptEx before connecting a
loopback client, verifies the completion key and OVERLAPPED identity, associates
the accepted socket with the same completion port, then submits an overlapped
WSARecv before sending a fixed payload. It checks the completed byte count and
every payload byte. A second pending read must complete with zero bytes after
the peer closes. Each GetQueuedCompletionStatus has a15second deadline.

Build ARM64 and i386 binaries with the pinned llvm-mingw compiler:

```sh
i686-w64-mingw32-clang -std=gnu11 -O2 -Wall -Wextra -Werror -static \
  tests/linux/win-socket-iocp.c -lws2_32 -o socket-iocp-i686.exe
aarch64-w64-mingw32-clang -std=gnu11 -O2 -Wall -Wextra -Werror -static \
  tests/linux/win-socket-iocp.c -lws2_32 -o socket-iocp-aarch64.exe
```

Preflight imports with `tools/pe-deps.py` and the staged native API-set schema.
Stage both executables under `C:\cef-probe` through WineDev and submit them
sequentially through the [runner's auxiliary lane](WIN-PROBE-RUNNER.md).
Retain the outer180second auxiliary bound because DLL initialization and the
loopback connect occur outside the completion deadlines. Require the three
checked accept/read/eof completions, `SOCKET_IOCP PASS`, and AUX_EXIT code0 for
each architecture. An auxiliary observation timeout alone is not a terminal
application state. Keep the live client running while observing the control.

This checks a local asynchronous socket path, including dynamically obtained
AcceptEx. Static import resolution alone does not prove that extension is
available. It does not qualify Chromium's message pump, its frame handshake,
TLS or the actual Battle.net login interface.
