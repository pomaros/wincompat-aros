<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-CON acceptance audit

**PASS for the specified Windows ARM64 console on AROS/QEMU.**
The [qualification evidence](runtime-evidence.json) binds the source, SDK, image,
PE/DLLs, compiler inputs, runtime verdict and preserved memory regression.
The unchanged Windows program completes without debugger breakpoints. This is
one qualified application profile, not general Windows or game compatibility.

## Requirement-by-requirement evidence

| Requirement | Evidence and inspected behavior | Result |
|---|---|---|
| Genuine unchanged Windows ARM64 PE | Original PE build receipt and binary SHA256 match; machine0xaa64, console subsystem3, original console.c hash and13 kernel32 imports unchanged. No AROS entry points in that program. | PASS |
| Real Wine execution | Genuine pinned Wine11.0 ntdll/kernel32/kernelbase hashes match the DLL build receipt. Real LdrInitializeThunk/NtContinue, imports, Windows API bodies and thread/process detach execute; the native backend supplies NT services, not a PE interpreter. | PASS |
| Write/read exact file bytes | The unchanged PE creates its DOS-backed file, writes34 bytes, resets position, reads and compares every byte, then closes it. Its unique PASS output is reachable only after these checks. Native create/truncate/exclusive-sharing preflight also passes. | PASS |
| Two Windows threads and synchronization | Actual native-backed creation/resume enters Wine startup. Both workers wait on the manual event; parent sets it, WaitAll completes, values100/101 and both exit codes0 are checked. Native controller joins both before publishing completion. Separate debugger evidence independently observes these values. | PASS |
| Verified stdout | Real typed inherited handle calls DOS Write. WineRun owns SYS_Output redirection, closes/reopens the file after child return and compares all68 bytes, rejecting extra bytes. Unique Windows PASS and independent-reread markers are required by the supervisor. | PASS |
| Expected process exit | Real RtlExitUserProcess calls NULL-handle phase, LdrShutdownProcess, then final current-process termination. Native EXIT status0 is checked after join; the caller independently observes command rc0. | PASS |
| Effective Wine services terminate without leaks | Before teardown: no child executions, outstanding waits, name fragments or queued service work. Wine object/memory ledgers close; stdout lease is released. Domain close succeeds and native live/pending/pages/domains/shared objects/metadata/tables/waits/deadlines/suspended counters are all zero. | PASS |
| Coherent isolated bounded runtime | SDK, image and production core all identify93305c7a54e. Fresh exclusive profile lock, explicit TCG/two CPUs, independent stopped-guest preflight,90-second deadline and45-second observation. Runtime verdict PASS with no failures,62.3 seconds; no debugger script used. | PASS |
| Reproducible identities | All19082 recorded qualification input hashes matched after execution. Thirty Wine patches replay exactly to the recorded source tree. Receipt includes binaries, installed modules, commands and versions; source commit fac18c8 contains the qualified integration. | PASS |
| Preserved W-MEM regression | Full coherent regression on the same core passes every recorded mechanism flag, including full contexts, faults, waits/deadlines, suspension, SMP and zero backing. Kernel code did not change during the Wine exit/output lots. | PASS |
| Ownership, publication and cleanup | Generic OS changes live only in public aros-core; Wine LGPL backend in private wine-aros, original MIT integration here. Both private visibilities verified. PomAROS commits integrated; upstream push disabled; no product pins, M1/GPU or Apple-private source changes. Replay worktrees and superseded unconsumed source/SDK removed after review. Qualified source/SDK/base images retained. | PASS |
| Documentation and limits | Plan/roadmap, backend contracts, source receipts, this audit and continuation document identify the qualified scope and unsupported capabilities. Generic upstream candidates are classified separately; no external submission is implied. | PASS |

The public-handle count is not a live-thread count. Native EXIT's argument is in
AROSRestrictedResult.status; value is shared-domain data. The exit-code debugger
check caught and rejected the earlier wrong-field integration before acceptance.
Output tests reject bad provider counts and errors; thread tests retain exited
handles and distinguish exit259 from readiness; wait tests cover signal/deadline
races, cancellation and all-wait consumption. These HOST checks supplement the
real application run and do not substitute for it.

## Evidence classes and retained artifacts

- [Final no-debugger runtime](runtime-evidence.json): full application acceptance.
- [Complete debugger observation](process-exit-evidence.json): actual Wine
  process-detach path and independent runtime values; its harness result stays
  exploratory FAIL even though the observed path succeeds.
- [Pinned DLL build](pe-dll-evidence.json): compilation/provenance only.
- `artifacts/w-con-process-exit-checks/`: three process-exit HOST suites, layout,
  AROS compilation and complete30-patch replay; not native execution by itself.
- `artifacts/w-con-fat-lock-regression/result.json`: full preserved W-MEM gate.
- `artifacts/w-con-console-acceptance/`: final receipt, serial log, native
  executables, input identities and supervisor verdict. The supervisor removed
  its disposable runtime disk as recorded by image_kept=false. No post-run host
  disk inspection is claimed; independent output reread occurred in WineRun.

## Scope boundaries

The console joins its workers before exit. Forced process termination with other
live/pending threads explicitly refuses; it is not simulated. Arbitrary NT
contexts/SEH edits, user APCs, named synchronization, broad language/loader
profiles and arbitrary file shapes are not qualified. File transport is bounded
to128 bytes per call. The observed Windows workers inherit CPU mask1; the
separate W-MEM regression establishes the underlying SMP mechanisms.

No GUI, x86/x64 translation, Battle.net, Diablo IV or physical M1 run is claimed.
The maintained PomAROS core is required; stock upstream AROS compatibility and
upstream acceptance are not prerequisites or consequences of this result.

## Reproduction

Use the exact source/SDK/base image and Wine inputs listed in runtime-evidence.json.
The retained command is
`artifacts/w-con-process-exit-checks/acceptance-command.json`; choose a fresh
`--out` and keep `--coherent`. Omit `--debugger-script`. The driver rebuilds the
native controller/runner and enforces input hashes, all application/output/
cleanup markers and the native SMP platform gate. It never overwrites a prior
profile. A diagnostic run uses a fresh profile and records observations separately.
