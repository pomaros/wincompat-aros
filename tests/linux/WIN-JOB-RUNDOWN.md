<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows diagnostic process-tree retirement

`win-job-rundown.c` checks that closing the last handle of a Windows job with
`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` terminates its child and a grandchild in
a nested job. It also starts a process outside the job and requires that
process to survive. All fixture processes have a bounded lifetime; the parent
retains handles and cleans up its own processes on failure.

Build the i386 fixture with the pinned llvm-mingw compiler using
`-O2 -Wall -Wextra -Werror -municode`, then execute `job-rundown32.exe` through
the existing Wine runner auxiliary slot. Require `JOB_RUNDOWN PASS`, at least
two descendants, `unrelated_alive=1`, and the auxiliary process's exit code0.
Compilation or a HOST mock is not Wine/AROS evidence.

The Battle.net diagnostic helper creates its Agent and client suspended,
assigns them to a non-inheritable job, then resumes them. Its existing timeout
and forced-stop policy applies to the whole owned process tree. This is intended to prevent
a renderer or debugger from retaining the Wine session after the main process
exits. Nested-job support is required because the client can create sandbox
jobs. The helper's application launch and complete native worker retirement
must also be verified; the fixture alone does not qualify Battle.net.

This remains a bounded diagnostic launcher. A game installation must not be
started under a helper that forcibly stops its processes at the diagnostic
deadline. Graceful Agent shutdown is a separate requirement.

## Wine/AROS evidence, 2026-11-11

`Build/w-bnet-job-rundown1/fixture-result.json` records two nested descendants
terminated, the unrelated process still alive and auxiliary exit0. In actual
session `Build/w-bnet-tdstate/lab/slowmap-job1`, Agent HTTP readiness and client
creation succeed; after verified WinPID328 is deliberately terminated, the
helper logs `job_stop=1 error=0` and exits24 for that forced client exit.
Runner QUIT follows; the controller joins153 workers and reports zero sockets
and NTSync contexts/objects/waits. See `helper-result.json` and its raw logs.
This validates one actual process-tree retirement. It does not qualify an
interactive client, performance, graceful Agent shutdown or installation.
The deployed experimental binary is `C:\cef-probe\agent-ipc-job32.exe`;
`bnet-lab.py client` still selects the earlier default helper.
