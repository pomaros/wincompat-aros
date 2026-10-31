<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

Run the unchanged Windows ARM64 console through real Wine on AROS/QEMU, with
verified stdout, real file write/read, two synchronized/joined Windows threads,
expected exit and drained services/domain. **Incomplete.** Do not reduce the
criterion or equate exploratory captures with full acceptance. No question is
pending for John. QEMU only; no M1/GPU/Apple-source work.

## Latest integrated increment: actual stdout write reaches process shutdown

Wine source is clean atc2544ba (29 patches), replay tree
38918df061ce5038b900bcb5563078a05a48894f. Use patch29 for the next run;
older captures below are retained history. Three output-stream HOST suites,
two file-I/O regression suites, Windows layout, AROS objects/assembly and complete
patch replay pass. Receipts: artifacts/w-con-output-checks/ and
artifacts/w-con-output-file-regression/.

Native run91654 is terminal exit1 (exploratory), debugger_exit0. It verifies
WaitAll, values100/101, both exit codes0, then actual stdout handle4 with the
exact68-byte PASS payload. NtWriteFile returns0 with IOSB status0/information68.
The program reaches NtTerminateProcess(NULL,0), pinned syscall0x2c at0x200064c60.
See docs/console/output-evidence.json. Independent stdout reread, complete process
shutdown and resource drain have NOT executed. Runtime disk and replay worktree
are removed; no guest/build is live. The native command and debugger are retained.

Patch29 adds typed WINE_AROS_OUTPUT8 and file_bind_output with write/release ops.
Lease ownership transfers only on successful handle insertion; close/destroy
releases exactly once. Stream read/seek/section and async writes are unsupported.
Actual short counts and provider failures are returned. WineProcess initializes
files and binds Output() before serializing params.stdout_handle. Native callback
uses DOS Write with no Seek; release drops the borrowed lease without Close.
The final files_destroy asserts zero leases. No duplicate native-file ownership.

WineRun redirects synchronous SystemTags via SYS_Output to real
VMWORK0:w-con-stdout.txt; it retains ownership, closes then reopens/read-compares
that file after child return. This is implemented but NOT runtime reached yet.
It prints the captured bytes and stdout verified marker only after comparison.
The driver already hashes/compiles WineRun; its final acceptance still requires
an intentionally impossible marker until process cleanup is implemented.

Next implement two-phase RtlExitUserProcess: NtTerminateProcess(NULL,status),
actual LdrShutdownProcess, final current-process(-1) termination. Preserve loader
cleanup and actual native join. EXIT's argument is result.status, not result.value
(shared domain word); this was caught and fixed by the patch28 exit-code capture.
Normal native exits are0..UINT32_MAX; negative status is fault/cancellation.
Native affinity is inherited1 here, normal native priority0 maps to Windows8;
this does not establish Windows workers executing on both CPUs.

Complete the domain/service cleanup checks and the maintained driver acceptance
markers, then run the full unchanged console without a debugger. Keep the full
coherent W-MEM regression receipt and audit every W-CON criterion before marking
the goal complete. Generic core and product pins have not changed in this lot.

## Verified boundary

The actual console creates its file (FILE_CREATED), writes34 bytes, resets its
position, reads identical bytes, closes the file and creates an unnamed manual
reset event. A later debugger capture executes the first creation/resume and follows the
child through LdrInitializeThunk/NtContinue to its actual worker and event wait.
See docs/console/thread-start-evidence.json for startup and
docs/console/wait-runtime-evidence.json for one successful event wait and worker
return0. Both workers are created/resumed; both exits and join are not proven.
[Runtime evidence](docs/console/file-runtime-evidence.json) binds the inputs,
return values and captures. The harness intentionally reports FAIL for exploratory
sessions; debugger_exit0 and the capture establish this limited observation.
Wait coordination is implemented and one native event-wait return is observed.
Two-worker join, stdout and clean Windows/process shutdown remain incomplete.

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
  4ec7bb5e1a8c66be049862d3cdfe5d1c4183fb0b. Wine11.0 base
  db11d0fe6a169c457e23d007e20404643d067aa8;25 patches replay to tree
  9cef5763434c6afbb1f32cea3d8cc47589a637ca. The actual file/event runtime
  evidence used patch22; patch24 is the first-thread startup cohort; patch25 adds object waits.
- Private patch repository: wine-aros maincffcf2b, pushed.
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

## Next implementation: actual Windows thread termination

Latest native run82353 is terminal exit1, expected exploratory harness result;
debugger_exit0. artifacts/w-con-thread-start-debug/thread-start-capture.json
records handle44, process1/thread2, TEB0x201020000, actual worker0x20400131c,
argument0, and event40 wait. Native serial confirms initial channel2 suspension.
Child stack is0x100053000..0x100093000, distinct from the parent's stack.
Runtime disk cleanup is complete under lock; no guest/build/push is live.

Patch24 protocol18 parses NtCreateThreadEx0x85, copies only low ULONG fields,
validates two nonoverlapping output attributes, and returns handle/PID/TID/TEB.
Protocol1 NtResumeThread0x52 calls actual native counted resume. Native code is
src/aros/WineProcess.c: native_thread list, create_thread, service_children.
The parent's creation work remains pending while the child boots. Child seed
has bit63 plus its Windows ID. process-payload.S skips process-image copying,
requests configuration(op20), initializes its TEB and context without resetting
PEB, then reports readiness(op21). The controller suspends the actual channel,
completes readiness and waits for PARKED|SUSPENDED before binding/publishing.
Child resumes into real Wine startup. General native failure/termination paths
are not qualified; current CHECK assertions remain diagnostic failure paths.
Unknown NT services still hold the whole controller for the debugger.
Protocol19 waits use retained objects, native wake generations and deadlines.

Thread object foundation is integrated in Wine patch23: thread.c/thread.h,
WINE_AROS_THREAD7, prepare (optional public handle), bind unique channel/TEB,
abort before bind, finish after native exit/join, retained acquire/snapshot/ready,
live lookups and last-thread query. Registry owns pending/live executions;
public close does not end them. Pending handles cannot be acquired. Finish and
abort release a borrowed pointer; do not use it afterward. Destroy refuses
until all executions are retired. Metadata alone does not suspend/start/stop
native threads and is linked into WineProcess with actual native creation/resume.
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

Patch25 supplies the wait coordinator with retained typed objects, actual
kernel wake generations/parking/deadlines, all-wait predicates and serialized
signal/timeout completion. HOST checks pass, but actual kernel parking, both
wait completions and native WaitAll are not proven by the latest capture. Loader critical sections can use
NtWaitForAlertByThreadId/NtAlertThreadByThreadId; latched thread alerts are
separate from unsupported user APC delivery.

Worker return uses real RtlExitUserThread: ThreadAmILastThread(class12) query,
LdrShutdownThread, then self termination. GetExitCodeThread uses
ThreadBasicInformation. Track live membership independently of handles and
retained exit records. RtlExitUserProcess makes a null-handle termination call,
executes LdrShutdownProcess, then terminates current process(-1); preserve this
ordering and join all native workers before domain teardown.

Latest run96612 is terminal exit1 with debugger_exit0 in
artifacts/w-con-wait-release-native-debug/. Both workers are created/resumed,
and SetEvent executes. A worker returns from its wait with status0 and reaches
RtlExitUserThread, then NtQueryInformationThread(self=-2,class12,size4).
The first captured waiter has TEB0x201020000, whereas the returning worker has
TEB0x201030000; do not infer both wait completions or kernel parking.
The disposable disk is removed under lock with a cleanup receipt. The patch25
replay worktree is removed; wine-aros origin/main contains cffcf2b.
Formal HOST/cross/replay receipts: artifacts/w-con-wait-transport-checks/.
Initial wait-layout compilation failed before QEMU (redundant ntstatus include);
the corrected cohort compiled and produced the native capture above.
Implement thread query classes12 and0, then admitted self NtTerminateThread
using native EXIT only after real LdrShutdownThread. Retire metadata after join.
WaitMultiple0x5b must observe both actual exits. Inspect races/loader alerts with
the independent debugger; do not bypass DLL thread attachment or serialize
workers artificially.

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
before each stage; last recorded remaining quota30%, handover_requiredfalse; recheck freshness.
