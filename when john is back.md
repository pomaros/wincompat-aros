<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Goal and boundaries

W-ISO is active, not complete. Coherent AROS/QEMU restricted admission passes. Native worker
and callback/reentry and owned-page fault resumption have mixed-build runtime
evidence. Queued/running cancellation and held-worker close also pass. External parked-worker and restricted owner removal also pass, including
deferred backing reclamation. Two-CPU migration/TLB/reclamation still need
implementation and qualification. Wine has
not run. Product pins and validated reference images remain unchanged.

John/other agents own Ferail/Zed GPU and the M1. This work is QEMU only. Follow
`../pomaros-qemu/AGENTS.md`: isolated locked profiles, debugger before speculative
fixes, targeted verification and cleanup of our obsolete resources only.
Generic OS work belongs to the canonical `aros-core` Git repository; Apple
hardware-specific code stays private. No upstream submission is authorized.

## Authoritative source and build locations

- Canonical `../aros-core` and its public review branch are at `db1ab8da955`:
  restricted execution, worker, callbacks, fault upcalls, cancellation/drain, worker and owner retirement.
- Active implementation worktree `../Build/w-iso-integration-source`, branch
  `work/w-iso-integration`, is at `db1ab8da955`: integrated terminal freeze and
  remote dispatch retirement fence, paired Exec/kernel/task API v5. HOST,
  compilation and two-CPU native retirement diagnostic pass.
- Mixed UP diagnostic SDK `../Build/wincompat-iso-admission-diagnostic` matches
  db1ab8da955. Focused kernel/stage2 build 51204 completed exit 0. The full owner
  regression plus three invalid-stack scheduling cases passes in
  `artifacts/w-iso-stack-coordinator` (session 72909 completed).
- Mixed SMP SDK `../Build/wincompat-iso-smp-diagnostic` also matches db1ab8da955;
  focused Exec/kernel/task/stage2 build 21285 completed exit 0. This latest
  build is compilation evidence only; the remote-removal runtime below was
  executed at the earlier source cohort.
- Frozen detached source `../Build/w-iso-admission-qualified-source` remains
  at `06ca9a527f8`, with coherent SDK `../Build/wincompat-iso-admission-qualified`.
  Build session **54950** completed, exit 0, target `apple-wanderer-payloads`.
  Log: `artifacts/w-iso-admission-candidate/build.log`. Distribution build session **7393** completed exit 0; log
  `artifacts/w-iso-admission-candidate/distribution-build.log` and detailed
  SDK `vm-distribution.log`. Keep its source frozen. It predates worker/callbacks.
- Passing older coherent native-entry SDK `../Build/wincompat-iso-entry` and
  `../Build/wincompat-iso-entry-efi/BOOTAA64.EFI` are retained. The original
  product SDK/image at 9b25c2456d7 is also unchanged.
- `wine-aros` remains at bootstrap d402333aaa82f9940783366190548a5f84f6103b;
  its patch series is empty.

The implementation worktree, frozen source, mixed SDK and coherent build are
active resources, not obsolete copies. Failed run disks are disposed by the
supervisor; their receipts/debugger captures are retained.

## Runtime evidence and active handles

- [Native-entry boot](docs/isolation/boot-evidence.json): coherent a550b6b4740,
  native dispatch/idle, timer and IRQ/platform regression PASS.
- [Restricted admission](docs/isolation/admission-evidence.json): actual AROS,
  two isolated tasks, 3,072 yields, six refused SVCs, confined fault, surviving
  task and heartbeat, three joined threads; mixed-build DIAGNOSTIC_PASS.
- [Native worker](docs/isolation/worker-evidence.json): actual AROS, 200 replies,
  eight invalid buffers, stale worker completion refusal, four distinct joined
  threads and parent rc=0; mixed-build DIAGNOSTIC_PASS at e1fa5c7e618.
- `artifacts/w-iso-callback-reentry-repeat/result.json`: candidate 1cb226589b0,
  200 callbacks/400 verified worker replies and ten rejected buffers/callback
  targets; actual AROS DIAGNOSTIC_PASS, heartbeat 2,459, after-fault 1,042.
- [Callback evidence](docs/isolation/callback-evidence.json): session 4682
  completed DIAGNOSTIC_PASS at 9bbae8d5f44, artifact
  `artifacts/w-iso-callback-admission`: 400 replies, 200 callbacks, 12 denied
  SVCs, 12 rejected submissions, heartbeat 2,298 (1,042 after fault), joined=4,
  parent rc=0. No QEMU guest remains live.
- HOST inactive-root access checks: `artifacts/w-iso-user-admission-host`,
  ASan/UBSan, 4K/16K, seven semantic mutants rejected. It is a diagnostic
  dirty-source receipt for the code subsequently committed as 1916834f479.

- [Fault resumption](docs/isolation/fault-evidence.json): session 87666 completed
  DIAGNOSTIC_PASS at ffd6b0e68ce, artifact `artifacts/w-iso-fault-resume`. Two
  owned-page write faults resume inside callbacks after permission repair and
  worker use; 402 replies, 200 callbacks, 18 denied SVCs, 16 rejected submissions,
  heartbeat 2,301 (1,044 after fault), four joined threads, parent rc=0.

- [Cancellation/close evidence](docs/isolation/close-evidence.json): session
  21899 completed DIAGNOSTIC_PASS at 72f8cfc25a9, artifact
  `artifacts/w-iso-cancel-close`. Queued cancellation before worker creation,
  two running cancellations and a fault-driven close with held worker lease
  pass; final post-drain data snapshots preserve both output sentinels. Three
  domains drain, three held worker acknowledgements, four threads joined,
  heartbeat 2,305 (1,039 after fault), parent rc=0. No QEMU remains live.

- [Worker retirement](docs/isolation/retirement-evidence.json): session 6704
  completed DIAGNOSTIC_PASS at ab8bb9776e1, artifact
  `artifacts/w-iso-worker-retirement-run`: externally removed parked Exec worker,
  output sentinel unchanged, five threads joined, four domains drained,
  heartbeat 2,305 (1,040 after fault), parent rc=0. No QEMU remains live.

- [Owner retirement](docs/isolation/owner-evidence.json): session 63632 completed
  DIAGNOSTIC_PASS at c412b0dc159, artifact `artifacts/w-iso-owner-retirement`.
  Eight externally removed owners retain backing while work is outstanding,
  then drain/reap all pages and reuse slots. Parent rc=0; no diagnostic QEMU live.
- [Coherent admission](docs/isolation/coherent-admission-evidence.json): session
  **87632** completed PASS_COHERENT_AROS at frozen 06ca9a527f8, artifact
  `artifacts/w-iso-admission-coherent-distribution-run`. Complete matching SDK,
  kernel/stage2 and distribution, no overrides: two tasks, 3,072 yields, six
  denied SVCs, confined fault and surviving task, heartbeat 2,082/1,042 after,
  three joins, parent rc=0. No QEMU remains live. SMP baseline build is listed below.

## Boot failure requiring follow-up

`artifacts/w-iso-callback-reentry-fixed` failed before the workload with
idle-wake compute FAIL, stage2 return 0x25/detail 0x40d. Independent QMP capture
`startup-debugger.json` confirms the terminal loop at 0x730df604; callback code
had not executed. The unchanged-source repeat passed, but that does not erase
the failure. The boot gate uses a 100 ms pending timer, a 10 ms wait and a
250 ms compute bound. Which predicate failed was not captured; sensitivity to
host scheduling is only a hypothesis. Inspect the predicate at failure before
changing the gate or claiming reproducible qualification. That guest is gone.

Earlier diagnosed failures are preserved: old stage2 expected an 848-byte
frame while the kernel reported 864; paired rebuilding fixed the ABI mismatch.
Guest code VA 0x10000000 collided with PCI, confirmed by debugger leaf
0x6000001000060f; mappings moved to 4 GiB. Saved task nesting bytes were 00 00
while active Exec counters were ff ff; admission now uses the active counters.

## Coherent qualification continuation

Distribution build 7393 and corrected package session 35811 completed exit 0.
Passing package: `artifacts/w-iso-admission-coherent-distribution`, Resources
contains the complete source-bound distribution. Runtime 87632 passes. Keep
this package, frozen source and SDK as the coherent admission reference.
The original boot-only package left WORK empty; run 3759 failed before QEMU.
Logs/receipts remain, obsolete generated files are removed. The private packager
uses maintained `distribution.py package`, checks WORK/System/C, and hashes
all SDK runtime inputs and packaging tools.

Next coherent cohort must include the later services/lifetime and SMP work;
do not promote the old admission result into that claim. The active mixed SDK
continues to serve focused iteration while its source branch evolves.

Diagnostic worker/callback runs use the retained product Resources directory:
`../pomaros-qemu/artifacts/consolidation-common-reference/PomAROS QEMU.app/Contents/Resources`.
Select `--service-proof` for e1fa5c7e618, `--callback-proof` for 9bbae8d5f44,
`--fault-proof` for ffd6b0e68ce, `--lifetime-proof` for 72f8cfc25a9, `--retirement-proof` for ab8bb9776e1, or `--owner-proof` for c412b0dc159.
Optional `--debugger-script` receives GDB port/output path and always produces
an exploratory result, never acceptance. Its timeout is 65 seconds.

## Remaining design questions

None requires interrupting authorized QEMU development.

1. External removal of native workers and restricted owners passes on UP.
   Static control slots avoid unpublished heap state; non-waiting page arena
   allocation and publication run under Forbid. Owner retirement cancels work,
   retains backing until leases drain, then reaps on native stacks. Eight
   repeated removals demonstrate slot reuse and zero retained backing. This
   does not establish arbitrary native allocator interruption or SMP: replace
   the UP scheduling exclusion with shared lifetime locking/quiescence before
   enabling multi-CPU admission.
2. Callback targets are checked inside immutable owned code, and continuation
   frames remain kernel-owned. A separate retained fault frame supports a
   resident owned-page write-permission upcall, including worker use inside a
   callback; PC/token/access refusal tests pass. General fault policies and
   arbitrary user register-context replacement are not implemented.
3. SMP admission remains disabled. A shared lock, CPU migration and remote TLB
   acknowledgements/quiescence are mandatory before enabling it.
4. Alias-wide executable-memory policy and Windows/translator JIT semantics
   remain separate work. These tests do not establish complete W^X policy.
5. Upstream acceptance is not a delivery dependency after the earlier POSIX
   refusal. Generic changes can be proposed later with evidence. D4Mac provides
   packaging guidance, not an AROS Metal/GPTK backend; no proprietary binaries
   have been imported.

Earlier qualified mechanisms remain in [W-SVC](docs/w2/GOAL-ACCEPTANCE.md),
[W-BUF](docs/buffers/ACCEPTANCE.md) and [root evidence](docs/isolation/root-evidence.json).

## SMP continuation and active build

[SMP audit](docs/isolation/SMP-AUDIT.md) identifies that Exec_RetireTask hides
identity but does not prove remote CPU quiescence. Remote removal needs a
terminal dispatch/frame/TLS acknowledgement before freeing context storage.
Coordinator locking at a0f996de7bd passes the full UP owner/worker regression
in `artifacts/w-iso-coordinator-lock` (session 1225 completed).

Frozen source `../Build/w-iso-smp-baseline-source` at c412b0dc159 and isolated
SDK `../Build/wincompat-iso-smp-baseline` are configured with --smp. Core,
PCI/virtio/USB drivers and workbench-c builds completed successfully.
[Native SMP baseline](docs/isolation/native-smp-evidence.json) passes supervised
TCG with two CPUs, compute/wake/register/teardown and widget evidence. It retains
restricted admission disabled and predates the remote retirement fence.
The first package attempt lacked Assign/MakeDir; the first actual boot had all
native SMP markers but failed an inappropriate headless-platform predicate.
Both failures remain in artifacts; the corrected native gate passed.

Diagnostic SDK `../Build/wincompat-iso-smp-diagnostic` is a separate cloned SMP
baseline. All 307 Exec/kernel objects and all 25 task.resource objects were
forced to rebuild; all three modules consume private bridge API v5. Paired
stage2 was linked too. `DEVELOPMENT-DELTA.json` binds their hashes and records
the bridge consumers. The passing retirement run used native binaries from 517b60013e7 and probe
source through 633061a2003. The diagnostic SDK has since advanced to db1ab8da955
for stack coordination; retain that distinction in future claims.

First remote run `artifacts/w-iso-remote-retirement-smp` failed before the
workload: synchronous startup kept Initial CLI alive, so CPU 1 had not started.
Live QMP inspection captured CPU 0 in KrnSwitch / Wait / WaitIO / DoIO and CPU 1
at reset; the probe rejected CPUCount != 2. No fence qualification follows.
The startup contract waits for Initial CLI to exit even after G4Ready.

The corrected run uses `restricted-vm-diagnostic.py --remote-retire-proof`, an
asynchronous RemoteRun, a bounded desktop-admission wait and a 10-second native
proof interval. Harness linger is 45 seconds; total runtime remains bounded at
90 seconds with stopped-debugger preflight and failure capture. Session 39515
completed DIAGNOSTIC_PASS. No QEMU or build is live. Output is
`artifacts/w-iso-remote-retirement-smp-run`; packaged baseline seed and WORK
volume are `artifacts/w-iso-remote-retirement-seed-async/Resources`. It replaces
Exec, kernel, task.resource and stage2 together. The seed is not a distribution.

[Retirement fence evidence](docs/isolation/retirement-fence-evidence.json):
12 HOST actual-body cases pass with seven negative controls. The real mixed-SDK
run passed all 24 remote victims (8 compute, 8 switching, 8 waiting), controller
removal, native SMP proof and observed-command-rc=0. The core task branch was
fast-forwarded into main at 633061a2003 and submitted to the authorized review
branch. Product pins and validated reference images are unchanged.

Intermediate async attempt failed compilation (DOS buffer signedness);
`...-smp-admitted` failed startup because my Run command duplicated the harness
stdout redirection. Shell convertRedir rejects this with ERROR_TOO_MANY_LEVELS;
live QMP captured the startup failure. The successful run removes that duplicate.

Next: restricted SMP admission stays disabled. Stack-failure serialization
and scheduler unlock-before-dispatch now pass the three actual AROS negative
stack cases. Implement shared slot publication/reaping, respecting
PageMapLock -> coordinator -> scheduler/task ordering. Audit instruction cache
visibility, migration root/TLS and remote owner/worker retirement before enabling
admission. Then run full restricted two-CPU proof and build the coherent latest
SDK/distribution. The native fence pass alone does not finish W-ISO.

## Reported Ferail overlap on M1

John reports Ferail's own Preferences window is clipped behind its main window
on M1. Read-only source inspection finds a strong overlay-lifetime hypothesis:
GL and Vulkan presentation share a single DCP overlay claim; other windows fall
back to copying. Visibility is checked during present; the claim operation has
no window-stack visibility check. If the existing owner does not redraw after
Preferences opens, its hardware plane can persist above the framebuffer.
This is not evidence of a one-GPU-window rendering limit. Confirm against the
installed binary and observe overlay release when opening/raising another window.
John clarified this discussion belongs to another thread; no GPU work is
part of the active W-ISO goal. No M1 access or GPU source edits were made; John owns that work.
