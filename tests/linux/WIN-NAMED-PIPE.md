<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows message-pipe completion control

`win-named-pipe.c` uses public Windows APIs to exchange a 288-byte request and
a 24-byte response through an overlapped message-mode named pipe. Both receivers
submit a pending read before the peer writes. Each message is read in two
fragments, checking `ERROR_MORE_DATA`, exact counts, every payload byte and
event completion. A responder thread is joined and its exit code is checked.

`--cross-process` starts a separate client process. Named events coordinate the
pending reads, and the parent requires a zero child exit. This mode exercises
process creation and shared event identities as well as pipe completion.

```sh
aarch64-w64-mingw32-clang -std=gnu11 -O2 -Wall -Wextra -Werror \
  -static -municode -mwindows tests/linux/win-named-pipe.c -o npipe.exe
```

Preflight imports with `tools/pe-deps.py` and the selected native API-set schema.
Run one instance at a time in an owned prefix. The program writes
`C:\cef-probe\npipe.log`; the separate client writes `npipe-child.log` there.
Require the two pending reads, six checked transfers across both logs, parent
`NPIPE PASS cross_process=1`, child `NPIPE CLIENT PASS`, zero parent/child exits
and controller rundown. Each transfer wait is bounded at ten seconds; child
startup and process exit have thirty-second waits.

For a component control before full prefix initialization, use a dedicated
controller and prefix with standard Wine `WINEBOOTSTRAPMODE=1` and
`WINEDLLOVERRIDES=wineboot.exe=d`. Bootstrap mode permits Wine's builtin DLL
search without installed prefix placeholders; disabling wineboot separates the
pipe control from service installation. This configuration cannot qualify a
normal prefix, RPC service setup, CEF or Battle.net. Application runs retain
their ordinary initialization.

The fixture does not marshal RPC interfaces, register COM proxies or exercise
service-manager operations. A pass narrows a service initialization failure;
it does not prove that RPC works.
