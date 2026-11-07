<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Persistent Windows diagnostic runner

`win-probe-runner.c` keeps a Windows process alive while sequential diagnostic
children run. This should avoid restarting Wine services for every small test;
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
Only one child runs at a time. Updating the request queues the latest job;
intermediate requests may be overwritten, so wait for EXIT before issuing the
next test. A request with command `QUIT` exits after the active child completes.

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
