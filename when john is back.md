<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

Run the unchanged Windows ARM64 console through real Wine on AROS/QEMU, with
verified stdout, real file write/read, two synchronized/joined Windows threads,
expected exit and drained services/domain. **Incomplete.** Do not reduce the
criterion or equate exploratory captures with full acceptance. No question is
pending for John. QEMU only; no M1/GPU/Apple-source work.

## Verified boundary

The actual console creates its file (FILE_CREATED), writes34 bytes, resets its
position, reads identical bytes, closes the file and creates an unnamed manual
reset event. The debugger stops at NtCreateThreadEx, before creation executes.
[Runtime evidence](docs/console/file-runtime-evidence.json) binds the inputs,
return values and captures. The harness intentionally reports FAIL for exploratory
sessions; debugger_exit0 and the capture establish this limited observation.
Threads, waits, stdout and clean Windows/process shutdown remain unimplemented.

The coherent corrected core passes the full memory regression, retained_pages0,
and native DOS created/truncated outcomes, both exclusive sharing refusals,
content preservation and cleanup. The FAT reader-against-exclusive defect was
observed independently, fixed and qualified. Generic source is integrated and
pushed to aros-core main93305c7a54eb563c13b40663d2fdc77f008d6c2a.
No product CORE.lock/TOOLS.lock was changed; official upstream is fetch-only.

## Authoritative source and runtime inputs

- Core frozen source: ../Build/w-con-fat-lock-source at93305c7a54e.
- Coherent SMP SDK: ../Build/wincompat-con-fat-lock-candidate.
- Matching image: artifacts/w-con-fat-lock-distribution/Resources.
- Memory receipt: artifacts/w-con-fat-lock-regression/result.json.
- Build scripts/receipts: artifacts/w-con-fat-lock-build/.
- Wine source: ../Build/w-con-wine-source, work/w-con, clean at
  c75f41b2f88d579fc869e25a67a5be9990206e03. Wine11.0 base
  db11d0fe6a169c457e23d007e20404643d067aa8;23 patches replay to tree
  c5ecb5cc588698c967edf08fe2b7302a17d11ae2. The actual file/event runtime
  evidence used patch22; patch23 adds unlinked thread metadata only.
- Private patch repository: wine-aros mainfb7c2ab, pushed.
- Real pinned PE DLLs: ../Build/w-con-wine-tools/dlls/{ntdll,kernel32,kernelbase}/aarch64-windows/.
- Acceptance PE: artifacts/w-con-pe-relocatable/console.exe; source tests/w-con/console.c.
- Native integration: src/aros/WineProcess.c and src/aros/process-payload.S.
- Native/DLL bootstrap ABI: tests/w-con/wine-layout.c.

Build session54099 and guarded continuation42694 are terminal exit0. The latter
records DEBUGGER_RESULT_REQUIRES_REVIEW because its intentional exploratory
child exits1; that capture was reviewed successfully. Do not launch the old
continuation again or reuse its output paths. There is no live guest/build.
The debugger runtime disk was removed under its lock after lsof found no
consumers; capture and cleanup receipts remain in
artifacts/w-con-fat-lock-file-event-debug/.

## Next implementation: actual Windows threads and waits

Thread object foundation is integrated in Wine patch23: thread.c/thread.h,
WINE_AROS_THREAD7, prepare (optional public handle), bind unique channel/TEB,
abort before bind, finish after native exit/join, retained acquire/snapshot/ready,
live lookups and last-thread query. Registry owns pending/live executions;
public close does not end them. Pending handles cannot be acquired. Finish and
abort release a borrowed pointer; do not use it afterward. Destroy refuses
until all executions are retired. Metadata alone does not suspend/start/stop
native threads and is not yet linked into WineProcess.
Tests: artifacts/w-con-thread-object-checks/result.json and replay.json pass.
Thread basic/create layout checks and three HOST suites cover lifetime/rollback,
including valid exit259. Replay worktree is removed; no process is live.

Read [THREAD-PLAN.md](docs/console/THREAD-PLAN.md). Captured NtCreateThreadEx:
current process(-1), THREAD_ALL_ACCESS0x1fffff, CREATE_SUSPENDED1, ZeroBits0,
stack commit/reserve0, unnamed OBJECT_ATTRIBUTES. Two attributes in a72-byte
list: CLIENT_ID0x10003/size16 and TEB_ADDRESS0x10004/size8, both with output
pointers and null ReturnLength. The OBJECT_ATTRIBUTES padding is nonzero;
load Length and Attributes as ULONG32, not padded64-bit values.

Create one native restricted pthread per Windows thread with distinct channel,
TEB/mailbox/stack, unique ID and shared PEB. Publish only after actual initial
suspension and startup preparation; parent kernelbase touches activation state
before NtResumeThread. Child bootstrap must not recopy images or reset PEB.
Enter real LdrInitializeThunk, loader TLS/FLS/DLL thread attachment and NtContinue.
Keep controller servicing while a child registers; use explicit work ownership.

The event object/transport exists but no wait coordinator. Use retained typed
objects, actual kernel wake generations/parking/deadlines, all-wait predicates
and serialized signal/timeout completion. Loader critical sections can use
NtWaitForAlertByThreadId/NtAlertThreadByThreadId; latched thread alerts are
separate from unsupported user APC delivery.

Worker return uses real RtlExitUserThread: ThreadAmILastThread(class12) query,
LdrShutdownThread, then self termination. GetExitCodeThread uses
ThreadBasicInformation. Track live membership independently of handles and
retained exit records. RtlExitUserProcess makes a null-handle termination call,
executes LdrShutdownProcess, then terminates current process(-1); preserve this
ordering and join all native workers before domain teardown.

Stdout is currently handle0. Supply a real native output binding and verify
actual bytes. The native controller currently returns20 on incomplete startup;
change the acceptance path only once all actual Windows work and cleanup pass.

## Cleanup and preserved references

The superseded failing SDK ../Build/wincompat-con-file-info-smp-candidate was
removed after no-consumer checks. Configuration/distribution logs survive in
artifacts/w-con-file-info-smp-build/retired-sdk. Its failed native capture is in
artifacts/w-con-native-open-debug; both failed-run disks were cleaned under lock.
The integrated editable work/w-con-file-info worktree/branch is removed;
the frozen corrected source/SDK/image remain for the next Wine work.

Keep the accepted API30 context source identified by its evidence,
SDK ../Build/wincompat-con-context-candidate and
artifacts/w-con-context-distribution/Resources intact; authoritative identities
are in docs/memory/context-restore-evidence.json. Earlier W-MEM API28 reference
SDK ../Build/wincompat-mem-timeout-candidate and its image also remain intact.
See docs/memory/ACCEPTANCE-AUDIT.md and W-CON-CONTRACT.md for scope.

Continue autonomously, inspect new guest failures with the debugger, integrate
qualified lots and clean only our obsolete resources. Read the quota watcher
before each stage; last checked remaining quota30%, handover_requiredfalse.
