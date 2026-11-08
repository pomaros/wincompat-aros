<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Persistent Windows diagnostic runner

`win-probe-runner.c` keeps a Windows process alive while primary diagnostic
children run sequentially. One auxiliary diagnostic can run concurrently.
This should avoid restarting Wine services for every small test;
measure actual start/exit timings before claiming a speedup. It is diagnostic
infrastructure, not part of the Battle.net user interface.

Build as PE32 using the pinned llvm-mingw i686 compiler:

```sh
i686-w64-mingw32-clang -std=gnu11 -Wall -Wextra -Werror -O2 -static \
  tests/linux/win-probe-runner.c -o probe-runner.exe
```

Place it at `C:\cef-probe\probe-runner.exe`, and launch it through the maintained
LinuxHost/Wine controller with a fresh one-use entropy seed and the usual prefix.
CEF environment controls are inherited by children. Keep the profile lock and
outer QEMU bound. No mtools access while the VM runs or is paused; exchange
requests and retrieve logs through the live development agent.

Before starting, put a UTF-8 request at `C:\cef-probe\request.txt`:

```text
1
"C:\Program Files (x86)\Battle.net-before-alias\Battle.net.17986\memory-cow.exe"
END
```

Include the final newline. A complete request is a strictly increasing positive
numeric ID, one command line, and END. The reader rejects incomplete frames,
embedded NULs and multiline commands. IDs are local to one runner instance;
a new instance starts from0 and will execute the existing request once.
Only one primary child runs at a time. Updating the request queues the latest job;
intermediate requests may be overwritten, so wait for EXIT before issuing the
next test. A request with command `QUIT` exits after the active child completes.

`C:\cef-probe\aux-request.txt` uses the same frame with an independent increasing
ID. Clear it before each runner launch. An auxiliary child starts while a primary
child is active, inherits stdout and has a180second bound after CreateProcess
returns. AUX_START, AUX_EXIT, AUX_START_FAILED and AUX_STOP distinguish its
lifecycle in runner.log. A newer auxiliary request queues the latest command;
only one auxiliary child runs at once. Primary QUIT and the overall deadline
terminate an outstanding auxiliary child before closing its handles.

An auxiliary command `TERMINATE PID` acts inside the initialized runner instead
of creating another Windows tool. It refuses PID0, trailing text and its own PID;
opens the target with termination/query rights, records the resolved executable
path, then reports TerminateProcess's result and error. This is an owned-VM
diagnostic control. Its success marker acknowledges the API call; confirm actual
process retirement independently. It does not wait or assert the Windows exit code.

`C:\cef-probe\runner.log` is closed after each record and can be read live.
READY, START, EXIT and failures include GetTickCount64 timestamps, job IDs and
process IDs. Child stdout follows the inherited controller log. Requests are
commands in the owned diagnostic VM; keep credentials and MFA in the real GUI.

The runner defaults to20minutes after its main starts. WIN_PROBE_RUN_SECONDS
accepts60–3600seconds for a deliberately longer session. It terminates its directly
owned active child on deadline, and exits124. Descendants still depend on their
normal application teardown and the outer VM bound. It cannot swap the running
Wine DLLs or LinuxHost kernel; those changes require complete controller rundown.

Build1 compiles cleanly with Wall/Wextra/Werror. Its direct PE imports resolve
in the staged Wine tree. CRT API-set contracts map to ucrtbase.dll through the
actual staged apisetschema.dll. Pass that native DLL with pe-deps.py's
--api-set-schema option to resolve contracts and importer aliases. Without it,
the file-only scan reports the contracts as missing. The original schema/target
check is retained in Build/w-win-probe-runner1/dependencies.txt. Actual api36s run1 accepts job1, ignores an incomplete job2 frame, then accepts
completed job2. Both memory-test children exit0 in3.538/3.585seconds; the runner
stays alive and starts CEF as job3. The unchanged ID is not relaunched. Evidence:
Build/w-linux-launch/probe-runner1-events.log and probe-runner1-partial-events.log.
No completed CEF or full deadline/QUIT qualification follows from these checks.

Runner1's20minute bound was exercised during its second CEF test: DEADLINE at
3679210, DEADLINE_EXIT at3683156, controller done7c00. This interrupted visual
acceptance; a loaded page was not counted as a displayed page. Runner2 validates
the configurable duration and reports READY limit_ms=2700000 in the actual VM.
Its longer deadline and QUIT remain separately bounded, unqualified shutdown
cases until exercised.

The auxiliary lane is exercised with a90second Sleep process while a primary
CEF process remains active. AUX_STOP appears60209ms after AUX_START; a subsequent
DirectWrite probe starts and exits0 before the primary ends. Evidence:
Build/w-bnet-index1/session2-runner.log. These are component scheduling and
termination checks, not CEF painting or login acceptance.

`win-log-tail.c` snapshots the most recently modified regular file matching a
Windows path/glob. It opens the source with read/write/delete sharing, copies at
most the final64KiB to `C:\cef-probe\log-snapshot.txt`, then closes both files.
Build with the pinned ARM64 llvm-mingw compiler, `-O2 -static -municode -Wall
-Wextra -Werror`. Submit its executable and a quoted path/glob through the
auxiliary lane; require AUX_EXIT code0 and retrieve the snapshot through WineDev.
A file can grow while being read: the snapshot is bounded by the captured size,
not an atomic application checkpoint. The output may begin within a line when
truncated. This diagnostic does not edit the application log.

For a detached session without a functioning console, add
`-DWIN_LOG_TAIL_QUIET -Wl,--subsystem,windows` when compiling the collector.
The snapshot and exit code supply its result without a final console write.
Use an exact filename when identifying a particular application launch.
