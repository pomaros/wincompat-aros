<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Agent-style Windows process and socket diagnostic

`win-agent-ipc.c` starts a second copy of itself through CreateProcessW. The
child listens on an ephemeral IPv4 loopback port and publishes it in a flushed
file under `C:\cef-probe`. The parent discovers that port, performs a nonblocking
Winsock connect using select and SO_ERROR, sends a fixed HTTP request and checks
the exact response. Both processes close their sockets; the parent checks the
child's exit status, removes the port file and closes process handles.

The fixture measures CreateProcess entry/return, listener publication, port
discovery, connection and verified response separately. Port publication has a
180second bound after CreateProcess returns; the child accepts for120seconds.
Transfers have10second bounds. Keep the outer runner/VM bound because
CreateProcess itself can block. The parent terminates a lingering child on
failure. It does not contact Blizzard or use account data.

Build as PE32 with the pinned llvm-mingw compiler:

```sh
i686-w64-mingw32-clang -std=gnu11 -Wall -Wextra -Werror -O2 -static \
  tests/linux/win-agent-ipc.c -lws2_32 -o agent-ipc.exe
```

Preflight imports with `tools/pe-deps.py`, passing the staged Wine directory and
its native API-set schema. Transfer the PE to `C:\cef-probe\agent-ipc.exe` using
WineDev and run it in the maintained Wine session through the
[persistent runner](WIN-PROBE-RUNNER.md). Its output goes to inherited stdout.
Require both `HTTP_SERVED` and `HTTP_VERIFIED`, final `PASS`, and exit0. A compile
or successful connect alone does not prove the request/response path. This
fixture does not qualify the actual Agent protocol, CEF or Battle.net login.

The separate `--battle` mode is an ordering experiment for the installed
Battle.net17986/Agent9852 pair. Run it only in a fresh owned Wine session after
the local IPC gate passes. It starts the real versioned Agent with `--autoclosedelay=1800`, reads the
published port from Agent.dat on each attempt, waits up to600seconds for an HTTP
response to a read-only root request and rechecks the published port. Only then
does it start
the installed Battle.net launcher with the software CEF arguments. Qt software
selection is explicitly set in the Windows environment before either process
starts: QT_QUICK_BACKEND=software, QT_FORCE_STDERR_LOGGING=1 and QSG_INFO=1.
Raw Unix QT_* variables are filtered by Wine11. The CEF IPC timeout argument
is600seconds; propagation into actual child command lines remains unverified. HTTP readiness accepts
any valid status class1–5; it does not imply a working Agent registration API.

The optional `--battle-no-sandbox` mode adds only Chromium's `--no-sandbox`
argument to the client command and logs an experiment marker. It retains Agent
ordering, Qt selection and the software rendering arguments. Compare it with
`--battle` and inspect actual child arguments; launcher arguments alone do not
establish propagation or successful browser creation.

The optional `--battle-debug` mode adds `--remote-debugging-port=9222` and
prints `BATTLE_CEF_DEBUG_PORT_9222` before launch. It retains the normal sandbox,
Agent ordering and rendering arguments. Verify a listening endpoint and actual
browser targets before using Chromium diagnostics; the marker only proves the
launcher selected the argument. Keep any host relay bound to loopback and avoid
collecting credential or MFA field values.

The client has a45minute wait bound by default. Set Windows
BATTLE_WARM_RUN_SECONDS to60–3600 to override it; malformed/out-of-range values
return27 before launch. An optional seconds argument, for example
`--battle 900`, sets this Windows environment control before validation.
The wrapper prints the selected duration and sandbox experiment state before
starting either process. It records the main-process wait result or its exact
hexadecimal exit status before reducing failures to the wrapper's result23/24.
`--watch-battle-exit PID SECONDS` independently watches an existing client for
up to120seconds. It verifies the process image basename, retains a query/wait
handle and reports its exact exit code without sending a close/kill request.
Run it in the runner's auxiliary slot and require its READY record before the
separate close action. A watcher exit0 means status was obtained, not that the
client exited successfully; timeout/error results must remain unqualified.
Keep the persistent runner and outer VM bounds longer than the selected
experiment. The diagnostic assigns Agent and client to an owned job, terminates
that job on completion/failure and closes its two direct process handles.
This forced descendant teardown is a diagnostic lifetime bound; it does not
qualify installation recovery. Agent readiness, client exit0 and login
acceptance are distinct results. The mode does not change persisted client
settings or enter credentials.
