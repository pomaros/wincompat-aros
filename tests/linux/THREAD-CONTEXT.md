<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows thread suspension and context control

`win-thread-sample.c` is a separate i386 diagnostic. Build with the same compiler
and flags below, then pass `PID TID ROUNDS`; TID0 enumerates the process's threads
(maximum256); PID0 resolves the owner of an explicit nonzero TID. ROUNDS is1–32.
It records available Windows thread descriptions, checks ownership, suspends one thread,
reads its control context and256 stack bytes, and resumes it before formatting
output. It preserves any preexisting suspension count. Module-relative stack
words are address candidates, not an unwound call chain. Require matching begin/
end records, successful context/resume fields, DONE and runner exit0. Inspect
unavailable-thread records separately; DONE does not guarantee every thread was
available. Capture changes scheduling and is unsuitable for startup performance
acceptance. A stalled API or interrupted inspector requires independent inspection
and recovery of the affected target; the runner deadline alone does not undo a
thread suspension. Use after preserving the unperturbed failure evidence.

`win-cef-roles.c` identifies the browser and renderer processes and selected
CEF thread descriptions before a capture. Build as i386 with the flags below;
it reads the matching 32-bit PEB and process parameters through Wine's process
query API. Output retains only process/thread IDs, role, renderer client ID and
selected descriptions, without retaining full command lines. Check query-failure
records as well as DONE and the runner exit. This enumerates roles; it does not
suspend threads or prove that any process is responsive.

`win-thread-context.c` starts a worker that increments a counter between Sleep
calls. The parent suspends it, reads a full architectural context, verifies a
nonzero instruction and stack pointer, checks that the counter stays fixed,
resumes it and requires further progress. Three rounds finish with a joined
worker and a closed thread handle. Stage messages distinguish a suspend wait,
context query and failed resume.

Build separate ARM64 and i386 executables using the pinned llvm-mingw compilers,
with `-std=gnu11 -Wall -Wextra -Werror -O2 -static`. Check the imports against
the corresponding installed Wine DLLs, including SuspendThread,
GetThreadContext and ResumeThread. Submit one executable at a time to the
[persistent runner](WIN-PROBE-RUNNER.md) auxiliary channel. Require its PASS
and AUX_EXIT code0 for the same job and process; the auxiliary bound limits a
stuck test. Record architecture and actual context values separately.

Option `--jit` replaces Sleep with repeated VirtualAlloc, code emission,
VirtualProtect, FlushInstructionCache, execution and VirtualFree, and performs
32 suspension rounds. Preflight those four additional exports. This stresses
the memory/translation critical sections separately from the Sleep control.

The default worker exercises suspension around Sleep and ordinary Windows thread
startup/teardown. It does not qualify arbitrary interrupted translated code,
SetThreadContext register edits, whole-process suspension, application watchdog
sampling or Battle.net login. A passing control narrows an application hang;
it does not establish that every context-control path works.
